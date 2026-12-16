#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dwrite_3.h>
#include <wrl/client.h>

#include "kernetile/text/font_engine.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <iterator>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <unordered_map>
#include <vector>

namespace kernetile::text {
namespace {
using Microsoft::WRL::ComPtr;

std::wstring utf16(std::string_view text) {
    if (text.empty()) return {};
    const int count = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(count, L'\0');
    if (count) MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), count);
    return result;
}

bool is_high_surrogate(wchar_t ch) { return ch >= 0xd800 && ch <= 0xdbff; }
bool is_low_surrogate(wchar_t ch) { return ch >= 0xdc00 && ch <= 0xdfff; }

std::vector<size_t> byte_offsets(std::wstring_view text) {
    std::vector<size_t> result(text.size() + 1);
    size_t byte = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        result[i] = byte;
        const auto ch = text[i];
        if (is_high_surrogate(ch) && i + 1 < text.size() && is_low_surrogate(text[i + 1])) {
            result[++i] = byte;
            byte += 4;
        } else {
            byte += ch < 0x80 ? 1 : ch < 0x800 ? 2 : 3;
        }
    }
    result.back() = byte;
    return result;
}

LOGFONTW system_font() {
    NONCLIENTMETRICSW settings{};
    settings.cbSize = sizeof(settings);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, settings.cbSize, &settings, 0))
        return settings.lfMessageFont;
    LOGFONTW fallback{};
    GetObjectW(GetStockObject(DEFAULT_GUI_FONT), sizeof(fallback), &fallback);
    return fallback;
}

struct Glyph {
    ComPtr<IDWriteFontFace> face;
    UINT16 index;
};

// 动态加载 dwrite.dll，避免系统缺少平台更新时直接崩溃
HRESULT call_dwrite_create_factory(DWRITE_FACTORY_TYPE type, REFIID iid, IUnknown** out) noexcept {
    using FnDWriteCreateFactory = HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);
    static HMODULE s_mod = LoadLibraryW(L"dwrite.dll");
    static FnDWriteCreateFactory s_fn = s_mod
        ? reinterpret_cast<FnDWriteCreateFactory>(GetProcAddress(s_mod, "DWriteCreateFactory"))
        : nullptr;
    if (!s_fn || !out) return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
    return s_fn(type, iid, out);
}

struct SharedDWriteBoot {
    std::mutex mutex;
    std::condition_variable cv;
    bool started{false};
    bool finished{false};
    ComPtr<IDWriteFactory> factory;
    ComPtr<IDWriteFactory2> factory2;
    ComPtr<IDWriteFactory5> factory5;
    ComPtr<IDWriteGdiInterop> gdi;
};

const std::shared_ptr<SharedDWriteBoot>& dwrite_boot_state() {
    static auto s_boot = std::make_shared<SharedDWriteBoot>();
    return s_boot;
}

void init_dwrite_boot_sync(SharedDWriteBoot& boot) {
    ComPtr<IDWriteFactory> f;
    ComPtr<IDWriteFactory2> f2;
    ComPtr<IDWriteFactory5> f5;
    ComPtr<IDWriteGdiInterop> g;
    if (SUCCEEDED(call_dwrite_create_factory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(f.GetAddressOf()))) && f) {
        f.As(&f2);
        f.As(&f5);
        f->GetGdiInterop(&g);
        // 顺带预热系统字体集合连接（Windows FontCache 服务），避免主线程首帧排版冷等
        ComPtr<IDWriteFontCollection> sys_coll;
        (void)f->GetSystemFontCollection(&sys_coll, FALSE);
    }
    std::lock_guard<std::mutex> lock(boot.mutex);
    boot.factory = std::move(f);
    boot.factory2 = std::move(f2);
    boot.factory5 = std::move(f5);
    boot.gdi = std::move(g);
    boot.finished = true;
}

std::wstring extract_first_family_name(IDWriteFontCollection* coll) {
    if (!coll || coll->GetFontFamilyCount() == 0) return {};
    ComPtr<IDWriteFontFamily> ff;
    ComPtr<IDWriteLocalizedStrings> names;
    if (SUCCEEDED(coll->GetFontFamily(0, &ff)) && ff &&
        SUCCEEDED(ff->GetFamilyNames(&names)) && names && names->GetCount() > 0) {
        UINT32 len = 0;
        if (SUCCEEDED(names->GetStringLength(0, &len)) && len > 0) {
            std::wstring real_family(len + 1, L'\0');
            if (SUCCEEDED(names->GetString(0, real_family.data(), len + 1))) {
                real_family.resize(len);
                return real_family;
            }
        }
    }
    return {};
}

// Win7/8/8.1 (IDWriteFactory v1) 内存字体流与集合加载器
class Win7MemoryFontFileStream final : public IDWriteFontFileStream {
public:
    explicit Win7MemoryFontFileStream(std::shared_ptr<const std::vector<uint8_t>> data) noexcept
        : m_data(std::move(data)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IDWriteFontFileStream)) {
            *out = static_cast<IDWriteFontFileStream*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return m_ref.fetch_add(1, std::memory_order_relaxed) + 1;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG prev = m_ref.fetch_sub(1, std::memory_order_acq_rel);
        if (prev == 1) delete this;
        return prev - 1;
    }

    HRESULT STDMETHODCALLTYPE ReadFileFragment(
        void const** fragmentStart, UINT64 fileOffset, UINT64 fragmentSize, void** fragmentContext) override {
        if (!fragmentStart || !fragmentContext) return E_POINTER;
        *fragmentStart = nullptr;
        *fragmentContext = nullptr;
        if (!m_data || fileOffset > m_data->size() || fragmentSize > (m_data->size() - fileOffset)) {
            return E_FAIL;
        }
        *fragmentStart = m_data->data() + static_cast<size_t>(fileOffset);
        return S_OK;
    }
    void STDMETHODCALLTYPE ReleaseFileFragment(void*) override {}
    HRESULT STDMETHODCALLTYPE GetFileSize(UINT64* fileSize) override {
        if (!fileSize) return E_POINTER;
        *fileSize = m_data ? static_cast<UINT64>(m_data->size()) : 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetLastWriteTime(UINT64* lastWriteTime) override {
        if (!lastWriteTime) return E_POINTER;
        *lastWriteTime = 0;
        return E_NOTIMPL;
    }

private:
    ~Win7MemoryFontFileStream() = default;
    std::atomic<ULONG> m_ref{1};
    std::shared_ptr<const std::vector<uint8_t>> m_data;
};

class Win7MemoryFontFileLoader final : public IDWriteFontFileLoader {
public:
    Win7MemoryFontFileLoader() noexcept { InitializeCriticalSection(&m_cs); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IDWriteFontFileLoader)) {
            *out = static_cast<IDWriteFontFileLoader*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return m_ref.fetch_add(1, std::memory_order_relaxed) + 1;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG prev = m_ref.fetch_sub(1, std::memory_order_acq_rel);
        if (prev == 1) delete this;
        return prev - 1;
    }

    uint32_t add_buffer(std::shared_ptr<const std::vector<uint8_t>> buf) {
        EnterCriticalSection(&m_cs);
        const uint32_t idx = static_cast<uint32_t>(m_buffers.size());
        m_buffers.push_back(std::move(buf));
        LeaveCriticalSection(&m_cs);
        return idx;
    }

    HRESULT STDMETHODCALLTYPE CreateStreamFromKey(
        void const* fontFileReferenceKey, UINT32 fontFileReferenceKeySize,
        IDWriteFontFileStream** fontFileStream) override {
        if (!fontFileStream) return E_POINTER;
        *fontFileStream = nullptr;
        if (!fontFileReferenceKey || fontFileReferenceKeySize != sizeof(uint32_t)) {
            return E_INVALIDARG;
        }
        uint32_t idx = 0;
        std::memcpy(&idx, fontFileReferenceKey, sizeof(idx));
        std::shared_ptr<const std::vector<uint8_t>> data;
        EnterCriticalSection(&m_cs);
        if (idx < m_buffers.size()) data = m_buffers[idx];
        LeaveCriticalSection(&m_cs);
        if (!data) return E_INVALIDARG;
        *fontFileStream = new Win7MemoryFontFileStream(std::move(data));
        return S_OK;
    }

private:
    ~Win7MemoryFontFileLoader() { DeleteCriticalSection(&m_cs); }
    std::atomic<ULONG> m_ref{1};
    CRITICAL_SECTION m_cs{};
    std::vector<std::shared_ptr<const std::vector<uint8_t>>> m_buffers;
};

class Win7MemoryFontFileEnumerator final : public IDWriteFontFileEnumerator {
public:
    Win7MemoryFontFileEnumerator(IDWriteFactory* factory,
                                 Win7MemoryFontFileLoader* file_loader,
                                 std::vector<uint32_t> keys) noexcept
        : m_factory(factory), m_file_loader(file_loader), m_keys(std::move(keys)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IDWriteFontFileEnumerator)) {
            *out = static_cast<IDWriteFontFileEnumerator*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return m_ref.fetch_add(1, std::memory_order_relaxed) + 1;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG prev = m_ref.fetch_sub(1, std::memory_order_acq_rel);
        if (prev == 1) delete this;
        return prev - 1;
    }

    HRESULT STDMETHODCALLTYPE MoveNext(BOOL* hasCurrentFile) override {
        if (!hasCurrentFile) return E_POINTER;
        m_current.Reset();
        const size_t next = static_cast<size_t>(m_index + 1);
        if (next >= m_keys.size()) {
            *hasCurrentFile = FALSE;
            return S_OK;
        }
        m_index = static_cast<int32_t>(next);
        const uint32_t key = m_keys[next];
        HRESULT hr = m_factory->CreateCustomFontFileReference(
            &key, sizeof(key), m_file_loader.Get(), &m_current);
        *hasCurrentFile = (SUCCEEDED(hr) && m_current) ? TRUE : FALSE;
        return hr;
    }

    HRESULT STDMETHODCALLTYPE GetCurrentFontFile(IDWriteFontFile** fontFile) override {
        if (!fontFile) return E_POINTER;
        if (!m_current) {
            *fontFile = nullptr;
            return E_FAIL;
        }
        *fontFile = m_current.Get();
        m_current->AddRef();
        return S_OK;
    }

private:
    ~Win7MemoryFontFileEnumerator() = default;
    std::atomic<ULONG> m_ref{1};
    ComPtr<IDWriteFactory> m_factory;
    ComPtr<Win7MemoryFontFileLoader> m_file_loader;
    std::vector<uint32_t> m_keys;
    int32_t m_index{-1};
    ComPtr<IDWriteFontFile> m_current;
};

class Win7MemoryFontCollectionLoader final : public IDWriteFontCollectionLoader {
public:
    explicit Win7MemoryFontCollectionLoader(Win7MemoryFontFileLoader* file_loader) noexcept
        : m_file_loader(file_loader) {
        InitializeCriticalSection(&m_cs);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        if (iid == __uuidof(IUnknown) || iid == __uuidof(IDWriteFontCollectionLoader)) {
            *out = static_cast<IDWriteFontCollectionLoader*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return m_ref.fetch_add(1, std::memory_order_relaxed) + 1;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG prev = m_ref.fetch_sub(1, std::memory_order_acq_rel);
        if (prev == 1) delete this;
        return prev - 1;
    }

    uint32_t register_snapshot(std::vector<uint32_t> keys) {
        EnterCriticalSection(&m_cs);
        const uint32_t epoch = ++m_epoch;
        m_snapshots[epoch] = std::move(keys);
        LeaveCriticalSection(&m_cs);
        return epoch;
    }

    HRESULT STDMETHODCALLTYPE CreateEnumeratorFromKey(
        IDWriteFactory* factory, void const* collectionKey, UINT32 collectionKeySize,
        IDWriteFontFileEnumerator** fontFileEnumerator) override {
        if (!fontFileEnumerator) return E_POINTER;
        *fontFileEnumerator = nullptr;
        if (!factory || !collectionKey || collectionKeySize != sizeof(uint32_t)) {
            return E_INVALIDARG;
        }
        uint32_t epoch = 0;
        std::memcpy(&epoch, collectionKey, sizeof(epoch));
        std::vector<uint32_t> keys;
        EnterCriticalSection(&m_cs);
        if (auto it = m_snapshots.find(epoch); it != m_snapshots.end()) {
            keys = it->second;
        }
        LeaveCriticalSection(&m_cs);
        if (keys.empty()) return E_INVALIDARG;
        *fontFileEnumerator = new Win7MemoryFontFileEnumerator(factory, m_file_loader.Get(), std::move(keys));
        return S_OK;
    }

private:
    ~Win7MemoryFontCollectionLoader() { DeleteCriticalSection(&m_cs); }
    std::atomic<ULONG> m_ref{1};
    CRITICAL_SECTION m_cs{};
    ComPtr<Win7MemoryFontFileLoader> m_file_loader;
    uint32_t m_epoch{0};
    std::unordered_map<uint32_t, std::vector<uint32_t>> m_snapshots;
};

class SystemTextEngine final : public ITextEngine {
public:
    SystemTextEngine() : m_font(system_font()) {
        const auto& boot = dwrite_boot_state();
        std::unique_lock<std::mutex> lock(boot->mutex);
        if (boot->started) {
            boot->cv.wait(lock, [&]() { return boot->finished; });
        } else {
            boot->started = true;
            lock.unlock();
            init_dwrite_boot_sync(*boot);
            boot->cv.notify_all();
            lock.lock();
        }
        m_factory = boot->factory;
        m_factory2 = boot->factory2;
        m_factory5 = boot->factory5;
        m_gdi = boot->gdi;
        if (m_factory) {
            ComPtr<IDWriteRenderingParams> rp;
            if (SUCCEEDED(m_factory->CreateRenderingParams(&rp)) && rp) {
                const DWRITE_PIXEL_GEOMETRY geom = rp->GetPixelGeometry();
                const float ct_level = rp->GetClearTypeLevel();
                m_cleartype_supported = (geom != DWRITE_PIXEL_GEOMETRY_FLAT && ct_level > 0.01f);
                m_cleartype_bgr = (geom == DWRITE_PIXEL_GEOMETRY_BGR);
            }
        }
    }

    ~SystemTextEngine() override {
        m_glyphs.clear();
        m_glyph_lookup.clear();
        m_custom_collection.Reset();
        m_custom_font_files.clear();
        if (m_factory5 && m_mem_loader) {
            (void)m_factory5->UnregisterFontFileLoader(m_mem_loader.Get());
            m_mem_loader.Reset();
        }
        if (m_factory && m_v1_collection_loader) {
            (void)m_factory->UnregisterFontCollectionLoader(m_v1_collection_loader.Get());
            m_v1_collection_loader.Reset();
        }
        if (m_factory && m_v1_file_loader) {
            (void)m_factory->UnregisterFontFileLoader(m_v1_file_loader.Get());
            m_v1_file_loader.Reset();
        }
        m_v1_keys.clear();
        m_owned_font_buffers.clear();
    }

    bool register_font_memory(std::string_view family_alias, std::span<const uint8_t> font_bytes) override {
        if (!m_factory || font_bytes.empty()) return false;
        if (!m_factory5) {
            return register_font_memory_v1(family_alias, font_bytes);
        }
        if (!m_mem_loader) {
            if (FAILED(m_factory5->CreateInMemoryFontFileLoader(&m_mem_loader)) || !m_mem_loader) {
                return false;
            }
            if (FAILED(m_factory5->RegisterFontFileLoader(m_mem_loader.Get()))) {
                m_mem_loader.Reset();
                return false;
            }
        }
        auto buf = std::make_unique<std::vector<uint8_t>>(font_bytes.begin(), font_bytes.end());
        ComPtr<IDWriteFontFile> font_file;
        if (FAILED(m_mem_loader->CreateInMemoryFontFileReference(
                m_factory5.Get(), buf->data(), static_cast<UINT32>(buf->size()), nullptr, &font_file)) || !font_file) {
            return false;
        }
        ComPtr<IDWriteFontSetBuilder1> builder;
        if (FAILED(m_factory5->CreateFontSetBuilder(&builder)) || !builder) return false;
        for (const auto& existing : m_custom_font_files) {
            (void)builder->AddFontFile(existing.Get());
        }
        if (FAILED(builder->AddFontFile(font_file.Get()))) return false;
        ComPtr<IDWriteFontSet> font_set;
        if (FAILED(builder->CreateFontSet(&font_set)) || !font_set) return false;
        ComPtr<IDWriteFontCollection1> collection;
        if (FAILED(m_factory5->CreateFontCollectionFromFontSet(font_set.Get(), &collection)) || !collection) {
            return false;
        }

        // 提取刚注册字体的真实族名 (用于 alias -> real_family 映射)
        std::wstring real_family;
        ComPtr<IDWriteFontSetBuilder1> probe_builder;
        ComPtr<IDWriteFontSet> probe_set;
        ComPtr<IDWriteFontCollection1> probe_coll;
        if (SUCCEEDED(m_factory5->CreateFontSetBuilder(&probe_builder)) && probe_builder &&
            SUCCEEDED(probe_builder->AddFontFile(font_file.Get())) &&
            SUCCEEDED(probe_builder->CreateFontSet(&probe_set)) && probe_set &&
            SUCCEEDED(m_factory5->CreateFontCollectionFromFontSet(probe_set.Get(), &probe_coll))) {
            real_family = extract_first_family_name(probe_coll.Get());
        }

        m_owned_font_buffers.push_back(std::move(buf));
        m_custom_font_files.push_back(std::move(font_file));
        m_custom_collection = std::move(collection);
        if (!family_alias.empty() && !real_family.empty()) {
            m_custom_family_aliases[std::string(family_alias)] = real_family;
        }
        m_metrics_cache.clear();
        return true;
    }

    bool register_font_memory_v1(std::string_view family_alias, std::span<const uint8_t> font_bytes) {
        if (!m_factory || font_bytes.empty()) return false;
        if (!m_v1_file_loader) {
            m_v1_file_loader.Attach(new Win7MemoryFontFileLoader());
            if (FAILED(m_factory->RegisterFontFileLoader(m_v1_file_loader.Get()))) {
                m_v1_file_loader.Reset();
                return false;
            }
        }
        if (!m_v1_collection_loader) {
            m_v1_collection_loader.Attach(new Win7MemoryFontCollectionLoader(m_v1_file_loader.Get()));
            if (FAILED(m_factory->RegisterFontCollectionLoader(m_v1_collection_loader.Get()))) {
                m_v1_collection_loader.Reset();
                return false;
            }
        }

        auto shared_buf = std::make_shared<std::vector<uint8_t>>(font_bytes.begin(), font_bytes.end());
        const uint32_t key = m_v1_file_loader->add_buffer(shared_buf);

        std::vector<uint32_t> next_keys = m_v1_keys;
        next_keys.push_back(key);
        const uint32_t coll_epoch = m_v1_collection_loader->register_snapshot(next_keys);
        ComPtr<IDWriteFontCollection> collection;
        if (FAILED(m_factory->CreateCustomFontCollection(
                m_v1_collection_loader.Get(), &coll_epoch, sizeof(coll_epoch), &collection)) || !collection) {
            return false;
        }

        std::wstring real_family;
        const uint32_t probe_epoch = m_v1_collection_loader->register_snapshot({key});
        ComPtr<IDWriteFontCollection> probe_coll;
        if (SUCCEEDED(m_factory->CreateCustomFontCollection(
                m_v1_collection_loader.Get(), &probe_epoch, sizeof(probe_epoch), &probe_coll))) {
            real_family = extract_first_family_name(probe_coll.Get());
        }

        m_v1_keys = std::move(next_keys);
        m_custom_collection = std::move(collection);
        if (!family_alias.empty() && !real_family.empty()) {
            m_custom_family_aliases[std::string(family_alias)] = real_family;
        }
        m_metrics_cache.clear();
        return true;
    }

    FontMetrics get_metrics(float size, std::string_view family, uint16_t font_weight, bool italic) override {
        uint32_t sb = 0;
        std::memcpy(&sb, &size, sizeof(sb));
        uint64_t h = 0xcbf29ce484222325ULL;
        auto mix = [&h](uint64_t v) noexcept { h ^= v; h *= 0x100000001b3ULL; };
        mix((static_cast<uint64_t>(sb) << 32u) | (static_cast<uint64_t>(font_weight) << 1u) | (italic ? 1u : 0u));
        for (unsigned char c : family) mix(c);
        if (auto it = m_metrics_cache.find(h); it != m_metrics_cache.end()) {
            return it->second;
        }
        FontMetrics res{size, size * 0.8f, -size * 0.2f, size};
        auto layout = make_layout(L"M", size, family, font_weight, italic);
        DWRITE_LINE_METRICS line{};
        UINT32 count = 0;
        if (layout && SUCCEEDED(layout->GetLineMetrics(&line, 1, &count)) && count) {
            res = {size, line.baseline, line.baseline - line.height, line.height};
        }
        if (m_metrics_cache.size() < 512) {
            m_metrics_cache.emplace(h, res);
        }
        return res;
    }

    TextLayoutResult shape_text(std::string_view text, float size, std::string_view family, uint16_t font_weight, bool italic, bool tabular_nums = false) override {
        TextLayoutResult result;
        result.metrics = get_metrics(size, family, font_weight, italic);
        result.total_height = result.metrics.line_height;
        if (text.empty()) { result.carets.push_back({0, 0}); return result; }
        const auto wide = utf16(text);
        const auto offsets = byte_offsets(wide);
        auto layout = make_layout(wide, size, family, font_weight, italic, tabular_nums);
        if (!layout) return result;
        DWRITE_TEXT_METRICS metrics{};
        if (SUCCEEDED(layout->GetMetrics(&metrics))) {
            result.total_width = metrics.widthIncludingTrailingWhitespace;
            float h = metrics.height;
            DWRITE_OVERHANG_METRICS overhang{};
            if (SUCCEEDED(layout->GetOverhangMetrics(&overhang)) && overhang.bottom > 0.0f) {
                h += overhang.bottom;
            }
            result.total_height = std::ceil(h);
        }
        Collector collector(*this, result, offsets);
        layout->Draw(nullptr, &collector, 0, 0);
        // 直接复用已转换的 wide / offsets 计算字素边界，消除重复 UTF-16 转换与纯 ASCII 下的 GetStringTypeW
        bool pure_ascii_no_cr = true;
        for (unsigned char ch : text) {
            if (ch >= 0x80 || ch == '\r') { pure_ascii_no_cr = false; break; }
        }
        result.carets.reserve(wide.size() + 1);
        if (pure_ascii_no_cr) {
            for (UINT32 pos = 0; pos <= static_cast<UINT32>(wide.size()); ++pos) {
                float x = 0, y = 0;
                DWRITE_HIT_TEST_METRICS hit{};
                layout->HitTestTextPosition(pos, FALSE, &x, &y, &hit);
                result.carets.push_back({static_cast<size_t>(pos), x});
            }
        } else {
            std::vector<WORD> categories(wide.size());
            if (!wide.empty()) GetStringTypeW(CT_CTYPE3, wide.data(), static_cast<int>(wide.size()), categories.data());
            auto push_caret = [&](UINT32 pos, size_t byte) {
                float x = 0, y = 0;
                DWRITE_HIT_TEST_METRICS hit{};
                layout->HitTestTextPosition(pos, FALSE, &x, &y, &hit);
                result.carets.push_back({byte, x});
            };
            push_caret(0, 0);
            for (UINT32 i = 1; i < static_cast<UINT32>(wide.size()); ++i) {
                const auto ch = wide[i];
                const bool joins = is_low_surrogate(ch) || (categories[i] & (C3_NONSPACING | C3_DIACRITIC | C3_VOWELMARK)) ||
                    ch == 0x200d || wide[i - 1] == 0x200d || (ch >= 0xfe00 && ch <= 0xfe0f) ||
                    (ch == L'\n' && wide[i - 1] == L'\r');
                if (!joins && offsets[i] < text.size()) {
                    push_caret(i, offsets[i]);
                }
            }
            push_caret(static_cast<UINT32>(wide.size()), text.size());
        }
        if (tabular_nums) {
            enforce_tabular_digits(result, text, size, family, font_weight, italic);
        }
        return result;
    }

    FontRasterResult rasterize_glyph(uint32_t id, float size, bool enable_stem_darkening) override {
        return rasterize_glyph_subpixel(id, size, 0.0f, enable_stem_darkening);
    }

    FontRasterResult rasterize_glyph_subpixel(uint32_t id, float size, float subpixel_x, bool) override {
        Glyph glyph{};
        if (id >= glyph_marker) {
            if (id - glyph_marker >= m_glyphs.size()) return {};
            glyph = m_glyphs[id - glyph_marker];
        } else {
            ComPtr<IDWriteFont> font;
            if (!m_gdi || FAILED(m_gdi->CreateFontFromLOGFONT(&m_font, &font)) ||
                FAILED(font->CreateFontFace(&glyph.face))) return {};
            glyph.face->GetGlyphIndices(&id, 1, &glyph.index);
        }

        DWRITE_GLYPH_RUN run{};
        run.fontFace = glyph.face.Get();
        run.fontEmSize = size;
        run.glyphCount = 1;
        run.glyphIndices = &glyph.index;

        // 优先走 IDWriteFactory2：先检测 COLR/CPAL 彩色 Emoji 图层，再走原生 8-bit 灰度抗锯齿
        if (m_factory2) {
            const DWRITE_RENDERING_MODE render_mode =
                (size <= 20.5f) ? DWRITE_RENDERING_MODE_NATURAL : DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC;

            ComPtr<IDWriteColorGlyphRunEnumerator> color_enum;
            if (SUCCEEDED(m_factory2->TranslateColorGlyphRun(
                    subpixel_x, 0.0f, &run, nullptr, DWRITE_MEASURING_MODE_NATURAL,
                    nullptr, 0, &color_enum)) && color_enum) {
                struct ColorLayer {
                    RECT box{};
                    float r{1.0f}, g{1.0f}, b{1.0f}, a{1.0f};
                    std::vector<uint8_t> alpha;
                };
                std::vector<ColorLayer> layers;
                RECT union_box{INT_MAX, INT_MAX, INT_MIN, INT_MIN};
                BOOL has_run = FALSE;
                while (SUCCEEDED(color_enum->MoveNext(&has_run)) && has_run) {
                    const DWRITE_COLOR_GLYPH_RUN* crun = nullptr;
                    if (FAILED(color_enum->GetCurrentRun(&crun)) || !crun) continue;
                    ComPtr<IDWriteGlyphRunAnalysis> layer_analysis;
                    if (FAILED(m_factory2->CreateGlyphRunAnalysis(
                            &crun->glyphRun, nullptr, render_mode, DWRITE_MEASURING_MODE_NATURAL,
                            DWRITE_GRID_FIT_MODE_ENABLED, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE,
                            crun->baselineOriginX, crun->baselineOriginY, &layer_analysis)) || !layer_analysis) {
                        continue;
                    }
                    RECT lbox{};
                    if (FAILED(layer_analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &lbox)) ||
                        lbox.right <= lbox.left || lbox.bottom <= lbox.top) {
                        continue;
                    }
                    const uint32_t lw = static_cast<uint32_t>(lbox.right - lbox.left);
                    const uint32_t lh = static_cast<uint32_t>(lbox.bottom - lbox.top);
                    ColorLayer layer{};
                    layer.box = lbox;
                    if (crun->paletteIndex == 0xFFFFu) {
                        layer.r = 1.0f; layer.g = 1.0f; layer.b = 1.0f; layer.a = 1.0f;
                    } else {
                        layer.r = std::clamp(crun->runColor.r, 0.0f, 1.0f);
                        layer.g = std::clamp(crun->runColor.g, 0.0f, 1.0f);
                        layer.b = std::clamp(crun->runColor.b, 0.0f, 1.0f);
                        layer.a = std::clamp(crun->runColor.a, 0.0f, 1.0f);
                    }
                    layer.alpha.resize(size_t(lw) * lh);
                    if (SUCCEEDED(layer_analysis->CreateAlphaTexture(
                            DWRITE_TEXTURE_ALIASED_1x1, &lbox,
                            layer.alpha.data(), static_cast<UINT32>(layer.alpha.size())))) {
                        union_box.left = std::min(union_box.left, lbox.left);
                        union_box.top = std::min(union_box.top, lbox.top);
                        union_box.right = std::max(union_box.right, lbox.right);
                        union_box.bottom = std::max(union_box.bottom, lbox.bottom);
                        layers.push_back(std::move(layer));
                    }
                }
                if (!layers.empty() && union_box.right > union_box.left && union_box.bottom > union_box.top) {
                    const uint32_t uw = static_cast<uint32_t>(union_box.right - union_box.left);
                    const uint32_t uh = static_cast<uint32_t>(union_box.bottom - union_box.top);
                    std::vector<float> acc_r(size_t(uw) * uh, 0.0f);
                    std::vector<float> acc_g(size_t(uw) * uh, 0.0f);
                    std::vector<float> acc_b(size_t(uw) * uh, 0.0f);
                    std::vector<float> acc_a(size_t(uw) * uh, 0.0f);
                    for (const auto& layer : layers) {
                        const uint32_t lw = static_cast<uint32_t>(layer.box.right - layer.box.left);
                        const uint32_t lh = static_cast<uint32_t>(layer.box.bottom - layer.box.top);
                        const int32_t ox = layer.box.left - union_box.left;
                        const int32_t oy = layer.box.top - union_box.top;
                        for (uint32_t ly = 0; ly < lh; ++ly) {
                            for (uint32_t lx = 0; lx < lw; ++lx) {
                                const uint8_t cov_u8 = layer.alpha[size_t(ly) * lw + lx];
                                if (cov_u8 == 0) continue;
                                const float sa = layer.a * (static_cast<float>(cov_u8) * (1.0f / 255.0f));
                                const float oma = 1.0f - sa;
                                const size_t dst = size_t(oy + static_cast<int32_t>(ly)) * uw + size_t(ox + static_cast<int32_t>(lx));
                                acc_r[dst] = layer.r * sa + acc_r[dst] * oma;
                                acc_g[dst] = layer.g * sa + acc_g[dst] * oma;
                                acc_b[dst] = layer.b * sa + acc_b[dst] * oma;
                                acc_a[dst] = sa + acc_a[dst] * oma;
                            }
                        }
                    }
                    FontRasterResult result{};
                    result.width = uw;
                    result.height = uh;
                    result.bearing_x = union_box.left;
                    result.bearing_y = -union_box.top;
                    result.is_color = true;
                    result.rgba8_bitmap.resize(size_t(uw) * uh * 4u, 0);
                    result.r8_bitmap.resize(size_t(uw) * uh, 0);
                    for (size_t i = 0; i < size_t(uw) * uh; ++i) {
                        const float a = std::clamp(acc_a[i], 0.0f, 1.0f);
                        result.r8_bitmap[i] = static_cast<uint8_t>(a * 255.0f + 0.5f);
                        if (a > 1e-4f) {
                            const float inv_a = 1.0f / a;
                            result.rgba8_bitmap[i * 4u + 0u] = static_cast<uint8_t>(std::clamp(acc_r[i] * inv_a, 0.0f, 1.0f) * 255.0f + 0.5f);
                            result.rgba8_bitmap[i * 4u + 1u] = static_cast<uint8_t>(std::clamp(acc_g[i] * inv_a, 0.0f, 1.0f) * 255.0f + 0.5f);
                            result.rgba8_bitmap[i * 4u + 2u] = static_cast<uint8_t>(std::clamp(acc_b[i] * inv_a, 0.0f, 1.0f) * 255.0f + 0.5f);
                            result.rgba8_bitmap[i * 4u + 3u] = static_cast<uint8_t>(a * 255.0f + 0.5f);
                        }
                    }
                    return result;
                }
            }

            // 小字号灰色抗锯齿不启用 grid-fit。grid-fit 把笔划吸附到整数像素，
            // 在 125% / 150% 这类分数缩放下会产生 1px/2px 的硬台阶：细、且粗细不匀。
            // 主流做法 (CoreText, Chrome/FreeType) 是光栅化真实几何覆盖率的灰阶蒙版，
            // 这里用高分辨率光栅化 + 盒式降采样得到亚像素均匀的笔划。
            const uint32_t ss = (size <= 12.0f) ? 3u : (size <= 30.0f) ? 2u : 1u;
            if (ss > 1) {
                DWRITE_GLYPH_RUN hi_run = run;
                hi_run.fontEmSize = size * static_cast<float>(ss);
                ComPtr<IDWriteGlyphRunAnalysis> hi_analysis;
                if (SUCCEEDED(m_factory2->CreateGlyphRunAnalysis(
                        &hi_run, nullptr, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                        DWRITE_MEASURING_MODE_NATURAL, DWRITE_GRID_FIT_MODE_DISABLED,
                        DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE,
                        subpixel_x * static_cast<float>(ss), 0.0f, &hi_analysis)) && hi_analysis) {
                    RECT box{};
                    if (SUCCEEDED(hi_analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &box)) &&
                        box.right > box.left && box.bottom > box.top) {
                        const int32_t ss_i = static_cast<int32_t>(ss);
                        const int32_t bw = box.right - box.left;
                        const int32_t bh = box.bottom - box.top;
                        // 让采样网格左/上边缘与 ss 对齐，降采样用整数盒式平均，无相位误差
                        const int32_t pad_l = ((box.left % ss_i) + ss_i) % ss_i;
                        const int32_t pad_t = ((box.top % ss_i) + ss_i) % ss_i;
                        const uint32_t hi_w = static_cast<uint32_t>((pad_l + bw + ss_i - 1) / ss_i * ss_i);
                        const uint32_t hi_h = static_cast<uint32_t>((pad_t + bh + ss_i - 1) / ss_i * ss_i);
                        std::vector<uint8_t> hi(size_t(hi_w) * hi_h, 0);
                        {
                            // CreateAlphaTexture 只写入 box 区域本身 (bw*bh)，再平移到对齐网格
                            std::vector<uint8_t> tmp(size_t(bw) * bh, 0);
                            if (SUCCEEDED(hi_analysis->CreateAlphaTexture(
                                    DWRITE_TEXTURE_ALIASED_1x1, &box, tmp.data(),
                                    static_cast<UINT32>(tmp.size())))) {
                                std::fill(hi.begin(), hi.end(), uint8_t(0));
                                for (int32_t y = 0; y < bh; ++y) {
                                    std::memcpy(hi.data() + size_t(y + pad_t) * hi_w + size_t(pad_l),
                                                tmp.data() + size_t(y) * bw, size_t(bw));
                                }
                                const uint32_t width = hi_w / ss;
                                const uint32_t height = hi_h / ss;
                                FontRasterResult result{
                                    width, height,
                                    (box.left - pad_l) / ss_i, -(box.top - pad_t) / ss_i,
                                    std::vector<uint8_t>(size_t(width) * height, 0)};
                                const float inv_n = 1.0f / static_cast<float>(ss * ss);
                                for (uint32_t y = 0; y < height; ++y) {
                                    for (uint32_t x = 0; x < width; ++x) {
                                        uint32_t sum = 0;
                                        for (uint32_t sy = 0; sy < ss; ++sy) {
                                            const uint8_t* row = hi.data() + size_t(y * ss + sy) * hi_w + size_t(x * ss);
                                            for (uint32_t sx = 0; sx < ss; ++sx) sum += row[sx];
                                        }
                                        result.r8_bitmap[size_t(y) * width + x] =
                                            static_cast<uint8_t>(static_cast<float>(sum) * inv_n + 0.5f);
                                    }
                                }
                                return result;
                            }
                        }
                    }
                }
            }

            ComPtr<IDWriteGlyphRunAnalysis> analysis;
            if (SUCCEEDED(m_factory2->CreateGlyphRunAnalysis(
                    &run, nullptr, render_mode, DWRITE_MEASURING_MODE_NATURAL,
                    DWRITE_GRID_FIT_MODE_ENABLED, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE,
                    subpixel_x, 0.0f, &analysis)) && analysis) {
                RECT box{};
                if (SUCCEEDED(analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_ALIASED_1x1, &box)) &&
                    box.right > box.left && box.bottom > box.top) {
                    const auto width = static_cast<uint32_t>(box.right - box.left);
                    const auto height = static_cast<uint32_t>(box.bottom - box.top);
                    FontRasterResult result{width, height, box.left, -box.top, std::vector<uint8_t>(size_t(width) * height)};
                    if (SUCCEEDED(analysis->CreateAlphaTexture(
                            DWRITE_TEXTURE_ALIASED_1x1, &box,
                            result.r8_bitmap.data(), static_cast<UINT32>(result.r8_bitmap.size())))) {
                        return result;
                    }
                }
            }
        }

        // 回退路径 (无 IDWriteFactory2): 使用中心子像素 G 通道，避免 (R+G+B)/3 盒式平均带来的额外水平模糊
        if (!m_factory) return {};
        ComPtr<IDWriteGlyphRunAnalysis> analysis;
        if (FAILED(m_factory->CreateGlyphRunAnalysis(&run, 1.0f, nullptr,
            DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, DWRITE_MEASURING_MODE_NATURAL, subpixel_x, 0, &analysis))) return {};
        RECT box{};
        if (FAILED(analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &box)) ||
            box.right <= box.left || box.bottom <= box.top) return {};
        const auto width = static_cast<uint32_t>(box.right - box.left);
        const auto height = static_cast<uint32_t>(box.bottom - box.top);
        std::vector<uint8_t> coverage(size_t(width) * height * 3);
        if (FAILED(analysis->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &box,
            coverage.data(), static_cast<UINT32>(coverage.size())))) return {};
        FontRasterResult result{width, height, box.left, -box.top, std::vector<uint8_t>(size_t(width) * height)};
        for (size_t i = 0; i < result.r8_bitmap.size(); ++i) {
            result.r8_bitmap[i] = coverage[i * 3 + 1];
        }
        return result;
    }

    [[nodiscard]] bool supports_cleartype() const noexcept override {
        return m_cleartype_supported;
    }

    FontRasterResult rasterize_glyph_cleartype(
        uint32_t glyph_id, float font_size, float subpixel_x = 0.0f,
        bool enable_stem_darkening = true) override
    {
        if (glyph_id == 0 || font_size <= 0.0f) return {};
        const float size = std::max(1.0f, font_size);
        Glyph glyph{};
        if (glyph_id >= glyph_marker) {
            if (glyph_id - glyph_marker >= m_glyphs.size()) return {};
            glyph = m_glyphs[glyph_id - glyph_marker];
        } else {
            ComPtr<IDWriteFont> font;
            if (!m_gdi || FAILED(m_gdi->CreateFontFromLOGFONT(&m_font, &font)) ||
                FAILED(font->CreateFontFace(&glyph.face))) return {};
            glyph.face->GetGlyphIndices(&glyph_id, 1, &glyph.index);
        }
        if (!glyph.face) return {};

        DWRITE_GLYPH_RUN run{};
        run.fontFace = glyph.face.Get();
        run.fontEmSize = size;
        run.glyphCount = 1;
        run.glyphIndices = &glyph.index;

        // 彩色 Emoji (COLR/CPAL) 仍优先走彩色图层路径
        if (m_factory2) {
            ComPtr<IDWriteColorGlyphRunEnumerator> color_enum;
            if (SUCCEEDED(m_factory2->TranslateColorGlyphRun(
                    subpixel_x, 0.0f, &run, nullptr, DWRITE_MEASURING_MODE_NATURAL,
                    nullptr, 0, &color_enum)) && color_enum) {
                return rasterize_glyph_subpixel(glyph_id, font_size, subpixel_x, enable_stem_darkening);
            }
        }

        ComPtr<IDWriteGlyphRunAnalysis> analysis;
        const DWRITE_RENDERING_MODE ct_mode =
            (size <= 20.5f) ? DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL : DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC;
        bool ok = false;
        if (m_factory2) {
            ok = SUCCEEDED(m_factory2->CreateGlyphRunAnalysis(
                     &run, nullptr, ct_mode, DWRITE_MEASURING_MODE_NATURAL,
                     DWRITE_GRID_FIT_MODE_ENABLED, DWRITE_TEXT_ANTIALIAS_MODE_CLEARTYPE,
                     subpixel_x, 0.0f, &analysis)) && analysis;
        }
        if (!ok && m_factory) {
            ok = SUCCEEDED(m_factory->CreateGlyphRunAnalysis(
                     &run, 1.0f, nullptr, ct_mode, DWRITE_MEASURING_MODE_NATURAL,
                     subpixel_x, 0.0f, &analysis)) && analysis;
        }
        if (!ok || !analysis) {
            return rasterize_glyph_subpixel(glyph_id, font_size, subpixel_x, enable_stem_darkening);
        }

        RECT box{};
        if (FAILED(analysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &box)) ||
            box.right <= box.left || box.bottom <= box.top) {
            return {};
        }
        const auto width = static_cast<uint32_t>(box.right - box.left);
        const auto height = static_cast<uint32_t>(box.bottom - box.top);
        std::vector<uint8_t> cov3(size_t(width) * height * 3u);
        if (FAILED(analysis->CreateAlphaTexture(
                DWRITE_TEXTURE_CLEARTYPE_3x1, &box,
                cov3.data(), static_cast<UINT32>(cov3.size())))) {
            return {};
        }

        FontRasterResult result{};
        result.width = width;
        result.height = height;
        result.bearing_x = box.left;
        result.bearing_y = -box.top;
        result.is_subpixel = true;
        result.rgba8_bitmap.resize(size_t(width) * height * 4u);
        const size_t px_count = size_t(width) * height;
        if (m_cleartype_bgr) {
            for (size_t i = 0; i < px_count; ++i) {
                result.rgba8_bitmap[i * 4u + 0u] = cov3[i * 3u + 2u];
                result.rgba8_bitmap[i * 4u + 1u] = cov3[i * 3u + 1u];
                result.rgba8_bitmap[i * 4u + 2u] = cov3[i * 3u + 0u];
                result.rgba8_bitmap[i * 4u + 3u] = 255u;
            }
        } else {
            for (size_t i = 0; i < px_count; ++i) {
                result.rgba8_bitmap[i * 4u + 0u] = cov3[i * 3u + 0u];
                result.rgba8_bitmap[i * 4u + 1u] = cov3[i * 3u + 1u];
                result.rgba8_bitmap[i * 4u + 2u] = cov3[i * 3u + 2u];
                result.rgba8_bitmap[i * 4u + 3u] = 255u;
            }
        }
        return result;
    }

private:
    static constexpr uint32_t glyph_marker = 1u << 31;

    class Collector final : public IDWriteTextRenderer {
    public:
        Collector(SystemTextEngine& engine, TextLayoutResult& output, const std::vector<size_t>& offsets)
            : m_engine(engine), m_output(output), m_offsets(offsets) {}
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** value) override {
            if (iid == __uuidof(IUnknown) || iid == __uuidof(IDWritePixelSnapping) || iid == __uuidof(IDWriteTextRenderer)) {
                *value = static_cast<IDWriteTextRenderer*>(this);
                AddRef();
                return S_OK;
            }
            *value = nullptr;
            return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }
        HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* disabled) override { *disabled = TRUE; return S_OK; }
        HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* matrix) override {
            *matrix = {1, 0, 0, 1, 0, 0};
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* scale) override { *scale = 1; return S_OK; }

        HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE,
            const DWRITE_GLYPH_RUN* run, const DWRITE_GLYPH_RUN_DESCRIPTION* description, IUnknown*) override {
            const float direction = run->bidiLevel & 1 ? -1.0f : 1.0f;
            std::vector<size_t> clusters(run->glyphCount);
            if (description && description->clusterMap) {
                for (UINT32 i = description->stringLength; i > 0; --i) {
                    const auto glyph = description->clusterMap[i - 1];
                    const auto position = description->textPosition + i - 1;
                    if (glyph < clusters.size() && position < m_offsets.size()) clusters[glyph] = m_offsets[position];
                }
            }
            for (UINT32 i = 0; i < run->glyphCount; ++i) {
                const float advance = run->glyphAdvances[i];
                const auto offset = run->glyphOffsets ? run->glyphOffsets[i] : DWRITE_GLYPH_OFFSET{};
                GlyphPlacement glyph{};
                glyph.glyph_id = m_engine.remember(run->fontFace, run->glyphIndices[i]);
                glyph.x = direction < 0 ? x - advance - offset.advanceOffset : x + offset.advanceOffset;
                glyph.y = y - offset.ascenderOffset;
                glyph.advance_x = advance;
                glyph.cluster = clusters[i];
                m_output.glyphs.push_back(glyph);
                x += advance * direction;
            }
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*, IUnknown*) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL, IUnknown*) override { return S_OK; }
    private:
        SystemTextEngine& m_engine;
        TextLayoutResult& m_output;
        const std::vector<size_t>& m_offsets;
    };

    uint32_t remember(IDWriteFontFace* face, UINT16 index) {
        const uint64_t key = (reinterpret_cast<uintptr_t>(face) << 16u) ^ static_cast<uint64_t>(index);
        auto it = m_glyph_lookup.find(key);
        if (it != m_glyph_lookup.end() &&
            it->second < m_glyphs.size() &&
            m_glyphs[it->second].face.Get() == face &&
            m_glyphs[it->second].index == index) {
            return glyph_marker + it->second;
        }
        const uint32_t slot = static_cast<uint32_t>(m_glyphs.size());
        m_glyphs.push_back({ComPtr<IDWriteFontFace>(face), index});
        m_glyph_lookup[key] = slot;
        return glyph_marker + slot;
    }

    std::wstring resolve_family(std::string_view family) {
        if (family.empty()) return std::wstring(m_font.lfFaceName);
        if (family == "monospace") {
            if (m_mono_family.empty() && m_factory) {
                ComPtr<IDWriteFontCollection> coll;
                if (SUCCEEDED(m_factory->GetSystemFontCollection(&coll)) && coll) {
                    static constexpr const wchar_t* kCandidates[] = {
                        L"Cascadia Mono", L"Cascadia Code", L"Consolas", L"Courier New"
                    };
                    for (const wchar_t* cand : kCandidates) {
                        UINT32 idx = 0;
                        BOOL exists = FALSE;
                        if (SUCCEEDED(coll->FindFamilyName(cand, &idx, &exists)) && exists) {
                            m_mono_family = cand;
                            break;
                        }
                    }
                }
                if (m_mono_family.empty()) m_mono_family = L"Consolas";
            }
            return m_mono_family;
        }
        return utf16(family);
    }

    ComPtr<IDWriteTextLayout> make_layout(std::wstring_view text, float size, std::string_view family, uint16_t font_weight, bool italic, bool tabular_nums = false) {
        if (!m_factory) return {};
        std::wstring name;
        IDWriteFontCollection* font_collection = nullptr;
        if (m_custom_collection && !family.empty()) {
            if (auto it = m_custom_family_aliases.find(std::string(family)); it != m_custom_family_aliases.end()) {
                name = it->second;
                font_collection = m_custom_collection.Get();
            } else {
                const auto wfam = utf16(family);
                UINT32 idx = 0;
                BOOL exists = FALSE;
                if (SUCCEEDED(m_custom_collection->FindFamilyName(wfam.c_str(), &idx, &exists)) && exists) {
                    name = wfam;
                    font_collection = m_custom_collection.Get();
                }
            }
        }
        if (name.empty()) {
            name = resolve_family(family);
        }
        if (!m_locale_init) {
            GetUserDefaultLocaleName(m_locale, static_cast<int>(std::size(m_locale)));
            m_locale_init = true;
        }
        const auto weight = static_cast<DWRITE_FONT_WEIGHT>(
            font_weight > 0 ? std::clamp<uint16_t>(font_weight, 100, 950)
                            : (m_font.lfWeight ? m_font.lfWeight : FW_NORMAL));
        const auto style_flag = (italic || m_font.lfItalic) ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;

        // 按 (name, font_collection, weight, style, size) 缓存 IDWriteTextFormat，避免首帧 200+ 次 COM 重复创建
        uint64_t fh = 14695981039346656037ULL;
        for (wchar_t ch : name) { fh ^= static_cast<uint64_t>(ch); fh *= 1099511628211ULL; }
        fh ^= reinterpret_cast<uintptr_t>(font_collection); fh *= 1099511628211ULL;
        fh ^= static_cast<uint64_t>(weight); fh *= 1099511628211ULL;
        fh ^= static_cast<uint64_t>(style_flag); fh *= 1099511628211ULL;
        const uint32_t sz_bits = static_cast<uint32_t>(std::lround(size * 100.0f));
        fh ^= static_cast<uint64_t>(sz_bits); fh *= 1099511628211ULL;

        ComPtr<IDWriteTextFormat> format;
        if (auto it = m_format_cache.find(fh); it != m_format_cache.end()) {
            format = it->second;
        } else {
            if (FAILED(m_factory->CreateTextFormat(name.c_str(), font_collection,
                weight, style_flag,
                DWRITE_FONT_STRETCH_NORMAL, size, m_locale, &format))) return {};
            format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            if (m_format_cache.size() < 512) {
                m_format_cache.emplace(fh, format);
            }
        }
        ComPtr<IDWriteTextLayout> layout;
        if (FAILED(m_factory->CreateTextLayout(text.data(), static_cast<UINT32>(text.size()), format.Get(), 65536, 65536, &layout)) || !layout)
            return {};
        if (tabular_nums && !text.empty()) {
            const auto is_ascii_digit = [](wchar_t ch) { return ch >= L'0' && ch <= L'9'; };
            const auto is_tabular_span_char = [&](size_t idx) {
                const wchar_t ch = text[idx];
                if (is_ascii_digit(ch)) return true;
                if (ch == L',' || ch == L'.') {
                    const bool prev_d = (idx > 0 && is_ascii_digit(text[idx - 1]));
                    const bool next_d = (idx + 1 < text.size() && is_ascii_digit(text[idx + 1]));
                    return prev_d || next_d;
                }
                return false;
            };
            bool has_digit = false;
            bool has_non_digit = false;
            for (size_t i = 0; i < text.size(); ++i) {
                if (is_ascii_digit(text[i])) has_digit = true;
                if (!is_tabular_span_char(i)) has_non_digit = true;
                if (has_digit && has_non_digit) break;
            }
            if (has_digit) {
                static constexpr DWRITE_FONT_FEATURE kDefaultFeatures[] = {
                    {DWRITE_FONT_FEATURE_TAG_STANDARD_LIGATURES, 1},
                    {DWRITE_FONT_FEATURE_TAG_CONTEXTUAL_LIGATURES, 1},
                    {DWRITE_FONT_FEATURE_TAG_CONTEXTUAL_ALTERNATES, 1},
                    {DWRITE_FONT_FEATURE_TAG_LOCALIZED_FORMS, 1},
                    {DWRITE_FONT_FEATURE_TAG_GLYPH_COMPOSITION_DECOMPOSITION, 1},
                    {DWRITE_FONT_FEATURE_TAG_REQUIRED_LIGATURES, 1},
                    {DWRITE_FONT_FEATURE_TAG_MARK_POSITIONING, 1},
                    {DWRITE_FONT_FEATURE_TAG_MARK_TO_MARK_POSITIONING, 1},
                };
                auto make_typography = [&](bool with_tnum) -> ComPtr<IDWriteTypography> {
                    ComPtr<IDWriteTypography> t;
                    if (FAILED(m_factory->CreateTypography(&t)) || !t) return {};
                    if (with_tnum) {
                        if (FAILED(t->AddFontFeature(DWRITE_FONT_FEATURE{DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES, 1})) ||
                            FAILED(t->AddFontFeature(DWRITE_FONT_FEATURE{DWRITE_FONT_FEATURE_TAG_PROPORTIONAL_FIGURES, 0})) ||
                            FAILED(t->AddFontFeature(DWRITE_FONT_FEATURE{DWRITE_FONT_FEATURE_TAG_CONTEXTUAL_ALTERNATES, 0})) ||
                            FAILED(t->AddFontFeature(DWRITE_FONT_FEATURE{DWRITE_FONT_FEATURE_TAG_KERNING, 0}))) {
                            return {};
                        }
                    } else {
                        if (FAILED(t->AddFontFeature(DWRITE_FONT_FEATURE{DWRITE_FONT_FEATURE_TAG_KERNING, 1}))) {
                            return {};
                        }
                    }
                    for (const auto& feature : kDefaultFeatures) {
                        if (with_tnum && feature.nameTag == DWRITE_FONT_FEATURE_TAG_CONTEXTUAL_ALTERNATES) {
                            continue;
                        }
                        if (FAILED(t->AddFontFeature(feature))) return {};
                    }
                    return t;
                };

                if (const auto tab_typography = make_typography(true)) {
                    const UINT32 total_len = static_cast<UINT32>(text.size());
                    bool ready = true;
                    if (has_non_digit) {
                        if (const auto def_typography = make_typography(false)) {
                            (void)layout->SetTypography(def_typography.Get(), DWRITE_TEXT_RANGE{0, total_len});
                        } else {
                            ready = false;
                        }
                    }
                    if (ready) {
                        size_t i = 0;
                        while (i < text.size()) {
                            while (i < text.size() && !is_tabular_span_char(i)) ++i;
                            if (i >= text.size()) break;
                            const size_t start = i;
                            while (i < text.size() && is_tabular_span_char(i)) ++i;
                            const DWRITE_TEXT_RANGE range{
                                static_cast<UINT32>(start),
                                static_cast<UINT32>(i - start)
                            };
                            (void)layout->SetTypography(tab_typography.Get(), range);
                        }
                    }
                }
            }
        }
        return layout;
    }

    struct TabularDigitCacheEntry {
        std::string family;
        float size = 0.0f;
        uint16_t weight = 0;
        bool italic = false;
        float advance = 0.0f;
    };

    float get_tabular_digit_advance(float size, std::string_view family, uint16_t font_weight, bool italic) {
        for (const auto& entry : m_tabular_advances) {
            if (entry.size == size && entry.weight == font_weight &&
                entry.italic == italic && entry.family == family) {
                return entry.advance;
            }
        }
        float max_adv = 0.0f;
        if (auto ref = make_layout(L"0123456789", size, family, font_weight, italic, true)) {
            DWRITE_CLUSTER_METRICS cm[10]{};
            UINT32 count = 0;
            if (SUCCEEDED(ref->GetClusterMetrics(cm, 10, &count))) {
                for (UINT32 i = 0; i < count; ++i) {
                    max_adv = std::max(max_adv, cm[i].width);
                }
            }
        }
        if (m_tabular_advances.size() >= 64) {
            m_tabular_advances.erase(m_tabular_advances.begin());
        }
        m_tabular_advances.push_back(TabularDigitCacheEntry{
            std::string(family), size, font_weight, italic, max_adv
        });
        return max_adv;
    }

    void enforce_tabular_digits(TextLayoutResult& result, std::string_view text,
                                float size, std::string_view family,
                                uint16_t font_weight, bool italic) {
        if (result.glyphs.empty() || text.empty()) return;
        bool any_ascii_digit = false;
        for (char ch : text) {
            if (ch >= '0' && ch <= '9') {
                any_ascii_digit = true;
                break;
            }
        }
        if (!any_ascii_digit) return;

        const float tab_adv = get_tabular_digit_advance(size, family, font_weight, italic);
        if (tab_adv <= 0.0f) return;

        float dx = 0.0f;
        std::vector<std::pair<size_t, float>> cluster_deltas;
        for (size_t i = 0; i < result.glyphs.size(); ++i) {
            auto& g = result.glyphs[i];
            g.x += dx;
            if (g.cluster >= text.size()) continue;
            const char ch = text[g.cluster];
            if (ch < '0' || ch > '9') continue;
            const bool prev_same = (i > 0 && result.glyphs[i - 1].cluster == g.cluster);
            const bool next_same = (i + 1 < result.glyphs.size() && result.glyphs[i + 1].cluster == g.cluster);
            if (prev_same || next_same) continue;

            const float delta = tab_adv - g.advance_x;
            if (std::abs(delta) > 1e-4f) {
                g.x += delta * 0.5f;
                g.advance_x = tab_adv;
                dx += delta;
                cluster_deltas.emplace_back(g.cluster, delta);
            }
        }

        if (std::abs(dx) > 1e-4f) {
            result.total_width += dx;
            for (auto& caret : result.carets) {
                float c_shift = 0.0f;
                for (const auto& [cluster, delta] : cluster_deltas) {
                    if (caret.byte > cluster) c_shift += delta;
                }
                caret.x += c_shift;
            }
        }
    }

    LOGFONTW m_font;
    std::wstring m_mono_family;
    wchar_t m_locale[LOCALE_NAME_MAX_LENGTH]{};
    bool m_locale_init{false};
    std::unordered_map<uint64_t, FontMetrics> m_metrics_cache;
    std::unordered_map<uint64_t, ComPtr<IDWriteTextFormat>> m_format_cache;
    ComPtr<IDWriteFactory> m_factory;
    ComPtr<IDWriteFactory2> m_factory2;
    ComPtr<IDWriteFactory5> m_factory5;
    ComPtr<IDWriteInMemoryFontFileLoader> m_mem_loader;
    ComPtr<IDWriteFontCollection> m_custom_collection;
    std::vector<std::unique_ptr<std::vector<uint8_t>>> m_owned_font_buffers;
    ComPtr<Win7MemoryFontFileLoader> m_v1_file_loader;
    ComPtr<Win7MemoryFontCollectionLoader> m_v1_collection_loader;
    std::vector<uint32_t> m_v1_keys;
    std::vector<ComPtr<IDWriteFontFile>> m_custom_font_files;
    std::unordered_map<std::string, std::wstring> m_custom_family_aliases;
    ComPtr<IDWriteGdiInterop> m_gdi;
    bool m_cleartype_supported{false};
    bool m_cleartype_bgr{false};
    std::vector<Glyph> m_glyphs;
    std::unordered_map<uint64_t, uint32_t> m_glyph_lookup;
    std::vector<TabularDigitCacheEntry> m_tabular_advances;
};
} // namespace

std::unique_ptr<ITextEngine> create_directwrite_engine() { return std::make_unique<SystemTextEngine>(); }
std::unique_ptr<ITextEngine> create_text_engine() { return create_directwrite_engine(); }

void prewarm_text_engine_async() {
    const auto& boot = dwrite_boot_state();
    {
        std::lock_guard<std::mutex> lock(boot->mutex);
        if (boot->started) return;
        boot->started = true;
    }
    std::thread([boot]() {
        init_dwrite_boot_sync(*boot);
        boot->cv.notify_all();
    }).detach();
}

std::vector<size_t> grapheme_boundaries(std::string_view text) {
    const auto wide = utf16(text);
    const auto offsets = byte_offsets(wide);
    std::vector<WORD> categories(wide.size());
    if (!wide.empty()) GetStringTypeW(CT_CTYPE3, wide.data(), static_cast<int>(wide.size()), categories.data());
    std::vector<size_t> boundaries{0};
    for (size_t i = 1; i < wide.size(); ++i) {
        const auto ch = wide[i];
        const bool joins = is_low_surrogate(ch) || (categories[i] & (C3_NONSPACING | C3_DIACRITIC | C3_VOWELMARK)) ||
            ch == 0x200d || wide[i - 1] == 0x200d || (ch >= 0xfe00 && ch <= 0xfe0f) ||
            (ch == L'\n' && wide[i - 1] == L'\r');
        if (!joins && offsets[i] < text.size()) boundaries.push_back(offsets[i]);
    }
    if (!text.empty()) boundaries.push_back(text.size());
    return boundaries;
}
} // namespace kernetile::text
