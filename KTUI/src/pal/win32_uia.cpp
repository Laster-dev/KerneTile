#if defined(_WIN32)

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "win32_uia.hpp"
#include <ole2.h>
#include <oleauto.h>
#include <uiautomation.h>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace ktui {
namespace {

struct UiaApi {
    using FnReturnRaw = LRESULT(WINAPI*)(HWND, WPARAM, LPARAM, IRawElementProviderSimple*);
    using FnHostFromHwnd = HRESULT(WINAPI*)(HWND, IRawElementProviderSimple**);
    using FnRaiseEvent = HRESULT(WINAPI*)(IRawElementProviderSimple*, EVENTID);
    using FnDisconnect = HRESULT(WINAPI*)(IRawElementProviderSimple*);

    HMODULE dll{nullptr};
    FnReturnRaw return_raw{nullptr};
    FnHostFromHwnd host_from_hwnd{nullptr};
    FnRaiseEvent raise_event{nullptr};
    FnDisconnect disconnect{nullptr};
    bool attempted{false};

    bool ensure_loaded() noexcept {
        if (attempted) return return_raw != nullptr;
        attempted = true;
        dll = LoadLibraryW(L"uiautomationcore.dll");
        if (!dll) return false;
        return_raw = reinterpret_cast<FnReturnRaw>(GetProcAddress(dll, "UiaReturnRawElementProvider"));
        host_from_hwnd = reinterpret_cast<FnHostFromHwnd>(GetProcAddress(dll, "UiaHostProviderFromHwnd"));
        raise_event = reinterpret_cast<FnRaiseEvent>(GetProcAddress(dll, "UiaRaiseAutomationEvent"));
        disconnect = reinterpret_cast<FnDisconnect>(GetProcAddress(dll, "UiaDisconnectProvider"));
        return return_raw != nullptr;
    }
};

UiaApi& uia_api() noexcept {
    static UiaApi api;
    return api;
}

std::wstring utf8_to_wide_uia(const std::string& utf8) {
    if (utf8.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}

CONTROLTYPEID to_uia_control_type(A11yRole role) noexcept {
    switch (role) {
        case A11yRole::Window:             return UIA_WindowControlTypeId;
        case A11yRole::Button:
        case A11yRole::ToggleButton:       return UIA_ButtonControlTypeId;
        case A11yRole::CheckBox:
        case A11yRole::Switch:             return UIA_CheckBoxControlTypeId;
        case A11yRole::RadioButton:        return UIA_RadioButtonControlTypeId;
        case A11yRole::TextField:
        case A11yRole::MultilineTextField:
        case A11yRole::PasswordField:      return UIA_EditControlTypeId;
        case A11yRole::Slider:             return UIA_SliderControlTypeId;
        case A11yRole::ComboBox:           return UIA_ComboBoxControlTypeId;
        case A11yRole::List:               return UIA_ListControlTypeId;
        case A11yRole::ListItem:           return UIA_ListItemControlTypeId;
        case A11yRole::Tab:                return UIA_TabItemControlTypeId;
        case A11yRole::TabList:            return UIA_TabControlTypeId;
        case A11yRole::Tree:               return UIA_TreeControlTypeId;
        case A11yRole::TreeItem:           return UIA_TreeItemControlTypeId;
        case A11yRole::Menu:               return UIA_MenuControlTypeId;
        case A11yRole::MenuItem:           return UIA_MenuItemControlTypeId;
        case A11yRole::Dialog:             return UIA_WindowControlTypeId;
        case A11yRole::StaticText:
        case A11yRole::Heading:            return UIA_TextControlTypeId;
        case A11yRole::ProgressBar:        return UIA_ProgressBarControlTypeId;
        case A11yRole::ScrollArea:         return UIA_PaneControlTypeId;
        case A11yRole::Toolbar:            return UIA_ToolBarControlTypeId;
        case A11yRole::Image:              return UIA_ImageControlTypeId;
        case A11yRole::Link:               return UIA_HyperlinkControlTypeId;
        case A11yRole::Group:
        case A11yRole::None:
        default:                           return UIA_GroupControlTypeId;
    }
}

class UiaNodeProvider;

struct UiaHostState {
    std::mutex mtx;
    HWND hwnd{nullptr};
    IA11yBridge* bridge{nullptr};
    float dpi_scale{1.0f};
    bool alive{true};
    std::unordered_map<uint32_t, UiaNodeProvider*> providers;

    UiaNodeProvider* get_or_create_locked(uint32_t node_id, const std::shared_ptr<UiaHostState>& self_sp);
    void release_all_locked();
};

class UiaNodeProvider final : public IRawElementProviderFragmentRoot,
                              public IRawElementProviderFragment,
                              public IRawElementProviderSimple,
                              public IInvokeProvider,
                              public IToggleProvider,
                              public ISelectionItemProvider,
                              public IValueProvider,
                              public IRangeValueProvider {
public:
    UiaNodeProvider(std::weak_ptr<UiaHostState> host, uint32_t node_id) noexcept
        : m_host(std::move(host)), m_node_id(node_id) {}

    void invalidate_host() noexcept { m_host.reset(); }

    // ==================== IUnknown ====================
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(m_ref.fetch_add(1, std::memory_order_relaxed) + 1);
    }

    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG next = static_cast<ULONG>(m_ref.fetch_sub(1, std::memory_order_acq_rel) - 1);
        if (next == 0) {
            delete this;
        }
        return next;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == __uuidof(IRawElementProviderSimple)) {
            *ppv = static_cast<IRawElementProviderSimple*>(this);
        } else if (riid == __uuidof(IRawElementProviderFragment)) {
            *ppv = static_cast<IRawElementProviderFragment*>(this);
        } else if (riid == __uuidof(IRawElementProviderFragmentRoot) && is_root()) {
            *ppv = static_cast<IRawElementProviderFragmentRoot*>(this);
        } else if (riid == __uuidof(IInvokeProvider)) {
            *ppv = static_cast<IInvokeProvider*>(this);
        } else if (riid == __uuidof(IToggleProvider)) {
            *ppv = static_cast<IToggleProvider*>(this);
        } else if (riid == __uuidof(ISelectionItemProvider)) {
            *ppv = static_cast<ISelectionItemProvider*>(this);
        } else if (riid == __uuidof(IValueProvider)) {
            *ppv = static_cast<IValueProvider*>(this);
        } else if (riid == __uuidof(IRangeValueProvider)) {
            *ppv = static_cast<IRangeValueProvider*>(this);
        } else {
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }

    // ==================== IRawElementProviderSimple ====================
    HRESULT STDMETHODCALLTYPE get_ProviderOptions(ProviderOptions* ret) override {
        if (!ret) return E_POINTER;
        // 严禁开启 UseComThreading，确保 UIA Provider 调用由系统封送至宿主 HWND 所在 UI 线程
        *ret = ProviderOptions_ServerSideProvider;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPatternProvider(PATTERNID pattern_id, IUnknown** ret) override {
        if (!ret) return E_POINTER;
        *ret = nullptr;
        auto host = m_host.lock();
        if (!host) return S_OK;
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        if (!node) return S_OK;

        const A11yRole role = node->info.role;
        if (pattern_id == UIA_InvokePatternId && role == A11yRole::Button) {
            *ret = static_cast<IInvokeProvider*>(this);
            AddRef();
        } else if (pattern_id == UIA_TogglePatternId &&
                   (role == A11yRole::CheckBox || role == A11yRole::Switch || role == A11yRole::ToggleButton)) {
            *ret = static_cast<IToggleProvider*>(this);
            AddRef();
        } else if (pattern_id == UIA_SelectionItemPatternId && role == A11yRole::RadioButton) {
            *ret = static_cast<ISelectionItemProvider*>(this);
            AddRef();
        } else if (pattern_id == UIA_ValuePatternId &&
                   (role == A11yRole::TextField || role == A11yRole::MultilineTextField || role == A11yRole::PasswordField)) {
            *ret = static_cast<IValueProvider*>(this);
            AddRef();
        } else if (pattern_id == UIA_RangeValuePatternId && node->info.has_range) {
            *ret = static_cast<IRangeValueProvider*>(this);
            AddRef();
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetPropertyValue(PROPERTYID prop_id, VARIANT* ret) override {
        if (!ret) return E_POINTER;
        VariantInit(ret);
        auto host = m_host.lock();
        if (!host) return S_OK;
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        if (!node) return S_OK;

        switch (prop_id) {
            case UIA_ControlTypePropertyId:
                ret->vt = VT_I4;
                ret->lVal = to_uia_control_type(node->info.role);
                break;
            case UIA_NamePropertyId: {
                const std::wstring w = utf8_to_wide_uia(node->info.name);
                ret->vt = VT_BSTR;
                ret->bstrVal = SysAllocString(w.c_str());
                break;
            }
            case UIA_IsEnabledPropertyId:
                ret->vt = VT_BOOL;
                ret->boolVal = ((node->info.state & A11yState_Disabled) == 0) ? VARIANT_TRUE : VARIANT_FALSE;
                break;
            case UIA_IsSelectionItemPatternAvailablePropertyId:
                ret->vt = VT_BOOL;
                ret->boolVal = node->info.role == A11yRole::RadioButton ? VARIANT_TRUE : VARIANT_FALSE;
                break;
            case UIA_SelectionItemIsSelectedPropertyId:
                if (node->info.role == A11yRole::RadioButton) {
                    ret->vt = VT_BOOL;
                    ret->boolVal = (node->info.state & A11yState_Selected) ? VARIANT_TRUE : VARIANT_FALSE;
                }
                break;
            case UIA_IsKeyboardFocusablePropertyId:
                ret->vt = VT_BOOL;
                ret->boolVal = ((node->info.state & A11yState_Focusable) != 0) ? VARIANT_TRUE : VARIANT_FALSE;
                break;
            case UIA_HasKeyboardFocusPropertyId:
                ret->vt = VT_BOOL;
                ret->boolVal = ((node->info.state & A11yState_Focused) != 0) ? VARIANT_TRUE : VARIANT_FALSE;
                break;
            case UIA_IsPasswordPropertyId:
                ret->vt = VT_BOOL;
                ret->boolVal = ((node->info.state & A11yState_Password) != 0) ? VARIANT_TRUE : VARIANT_FALSE;
                break;
            case UIA_IsContentElementPropertyId:
            case UIA_IsControlElementPropertyId:
                ret->vt = VT_BOOL;
                ret->boolVal = VARIANT_TRUE;
                break;
            default:
                break;
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_HostRawElementProvider(IRawElementProviderSimple** ret) override {
        if (!ret) return E_POINTER;
        *ret = nullptr;
        auto host = m_host.lock();
        if (!host) return S_OK;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (is_root_locked(host.get()) && host->hwnd && uia_api().host_from_hwnd) {
            return uia_api().host_from_hwnd(host->hwnd, ret);
        }
        return S_OK;
    }

    // ==================== IRawElementProviderFragment ====================
    HRESULT STDMETHODCALLTYPE Navigate(NavigateDirection dir, IRawElementProviderFragment** ret) override {
        if (!ret) return E_POINTER;
        *ret = nullptr;
        auto host = m_host.lock();
        if (!host) return S_OK;
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        if (!node) return S_OK;

        uint32_t target_id = 0u;
        switch (dir) {
            case NavigateDirection_Parent:          target_id = node->parent_id; break;
            case NavigateDirection_NextSibling:     target_id = node->next_sibling_id; break;
            case NavigateDirection_PreviousSibling: target_id = node->prev_sibling_id; break;
            case NavigateDirection_FirstChild:      target_id = node->first_child_id; break;
            case NavigateDirection_LastChild: {
                uint32_t cur = node->first_child_id;
                while (cur != 0u) {
                    const SemanticNode* c = host->bridge->find_semantic_node(cur);
                    if (!c || c->next_sibling_id == 0u) { target_id = cur; break; }
                    cur = c->next_sibling_id;
                }
                break;
            }
            default: break;
        }
        if (target_id != 0u) {
            if (UiaNodeProvider* p = host->get_or_create_locked(target_id, host)) {
                *ret = static_cast<IRawElementProviderFragment*>(p);
                p->AddRef();
            }
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetRuntimeId(SAFEARRAY** ret) override {
        if (!ret) return E_POINTER;
        *ret = nullptr;
        if (is_root()) return S_OK;
        SAFEARRAY* psa = SafeArrayCreateVector(VT_I4, 0, 2);
        if (!psa) return E_OUTOFMEMORY;
        int ids[2] = { UiaAppendRuntimeId, static_cast<int>(m_node_id) };
        for (LONG i = 0; i < 2; ++i) {
            SafeArrayPutElement(psa, &i, &ids[i]);
        }
        *ret = psa;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_BoundingRectangle(UiaRect* ret) override {
        if (!ret) return E_POINTER;
        *ret = UiaRect{0.0, 0.0, 0.0, 0.0};
        auto host = m_host.lock();
        if (!host) return S_OK;
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        if (!node || !host->hwnd) return S_OK;

        const float dpi = (host->dpi_scale > 0.1f) ? host->dpi_scale : 1.0f;
        POINT tl{ static_cast<LONG>(std::lround(node->bounds_window.min_x * dpi)),
                  static_cast<LONG>(std::lround(node->bounds_window.min_y * dpi)) };
        ClientToScreen(host->hwnd, &tl);
        ret->left = static_cast<double>(tl.x);
        ret->top = static_cast<double>(tl.y);
        ret->width = static_cast<double>(node->bounds_window.width() * dpi);
        ret->height = static_cast<double>(node->bounds_window.height() * dpi);
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetEmbeddedFragmentRoots(SAFEARRAY** ret) override {
        if (!ret) return E_POINTER;
        *ret = nullptr;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE SetFocus() override {
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (!host->alive || !host->bridge) return UIA_E_ELEMENTNOTAVAILABLE;
        A11yAction act{};
        act.kind = A11yActionKind::Focus;
        host->bridge->perform_semantic_action(m_node_id, act);
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_FragmentRoot(IRawElementProviderFragmentRoot** ret) override {
        if (!ret) return E_POINTER;
        *ret = nullptr;
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (!host->alive || !host->bridge) return UIA_E_ELEMENTNOTAVAILABLE;
        if (UiaNodeProvider* root = host->get_or_create_locked(host->bridge->root_node_id(), host)) {
            *ret = static_cast<IRawElementProviderFragmentRoot*>(root);
            root->AddRef();
        }
        return S_OK;
    }

    // ==================== IRawElementProviderFragmentRoot ====================
    HRESULT STDMETHODCALLTYPE ElementProviderFromPoint(double x, double y, IRawElementProviderFragment** ret) override {
        if (!ret) return E_POINTER;
        *ret = nullptr;
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (!host->alive || !host->bridge || !host->hwnd) return UIA_E_ELEMENTNOTAVAILABLE;
        host->bridge->ensure_a11y_tree_synced();

        POINT pt{ static_cast<LONG>(std::lround(x)), static_cast<LONG>(std::lround(y)) };
        ScreenToClient(host->hwnd, &pt);
        const float inv_dpi = (host->dpi_scale > 0.1f) ? (1.0f / host->dpi_scale) : 1.0f;
        const uint32_t hit_id = host->bridge->hit_test_semantic_node(PointF{pt.x * inv_dpi, pt.y * inv_dpi});
        if (hit_id != 0u) {
            if (UiaNodeProvider* p = host->get_or_create_locked(hit_id, host)) {
                *ret = static_cast<IRawElementProviderFragment*>(p);
                p->AddRef();
            }
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetFocus(IRawElementProviderFragment** ret) override {
        if (!ret) return E_POINTER;
        *ret = nullptr;
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (!host->alive || !host->bridge) return UIA_E_ELEMENTNOTAVAILABLE;
        host->bridge->ensure_a11y_tree_synced();
        const uint32_t fid = host->bridge->focused_node_id();
        if (fid != 0u) {
            if (UiaNodeProvider* p = host->get_or_create_locked(fid, host)) {
                *ret = static_cast<IRawElementProviderFragment*>(p);
                p->AddRef();
            }
        }
        return S_OK;
    }

    // ==================== IInvokeProvider ====================
    HRESULT STDMETHODCALLTYPE Invoke() override {
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (!host->alive || !host->bridge) return UIA_E_ELEMENTNOTAVAILABLE;
        A11yAction act{};
        act.kind = A11yActionKind::Invoke;
        return host->bridge->perform_semantic_action(m_node_id, act) ? S_OK : UIA_E_ELEMENTNOTENABLED;
    }

    // ==================== IToggleProvider ====================
    HRESULT STDMETHODCALLTYPE Toggle() override {
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (!host->alive || !host->bridge) return UIA_E_ELEMENTNOTAVAILABLE;
        A11yAction act{};
        act.kind = A11yActionKind::Toggle;
        return host->bridge->perform_semantic_action(m_node_id, act) ? S_OK : UIA_E_ELEMENTNOTENABLED;
    }

    HRESULT STDMETHODCALLTYPE get_ToggleState(ToggleState* ret) override {
        if (!ret) return E_POINTER;
        *ret = ToggleState_Off;
        auto host = m_host.lock();
        if (!host) return S_OK;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (const SemanticNode* node = resolve_node_locked(host.get())) {
            if (node->info.state & A11yState_Mixed) *ret = ToggleState_Indeterminate;
            else if (node->info.state & A11yState_Checked) *ret = ToggleState_On;
        }
        return S_OK;
    }

    // ==================== ISelectionItemProvider ====================
    HRESULT STDMETHODCALLTYPE Select() override {
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        IA11yBridge* bridge = nullptr;
        {
            std::lock_guard<std::mutex> lk(host->mtx);
            const SemanticNode* node = resolve_node_locked(host.get());
            if (!node || node->info.role != A11yRole::RadioButton) return UIA_E_ELEMENTNOTAVAILABLE;
            if (node->info.state & A11yState_Disabled) return UIA_E_ELEMENTNOTENABLED;
            bridge = host->bridge;
        }
        // UIA callbacks run on the HWND thread. Selection may synchronously change focus.
        A11yAction action{};
        action.kind = A11yActionKind::Select;
        return bridge->perform_semantic_action(m_node_id, action) ? S_OK : UIA_E_INVALIDOPERATION;
    }

    HRESULT STDMETHODCALLTYPE AddToSelection() override { return UIA_E_INVALIDOPERATION; }
    HRESULT STDMETHODCALLTYPE RemoveFromSelection() override { return UIA_E_INVALIDOPERATION; }

    HRESULT STDMETHODCALLTYPE get_IsSelected(BOOL* ret) override {
        if (!ret) return E_POINTER;
        *ret = FALSE;
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        if (!node || node->info.role != A11yRole::RadioButton) return UIA_E_ELEMENTNOTAVAILABLE;
        *ret = (node->info.state & A11yState_Selected) ? TRUE : FALSE;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_SelectionContainer(IRawElementProviderSimple** ret) override {
        if (!ret) return E_POINTER;
        // Radio groups are layout containers without a semantic selection provider.
        *ret = nullptr;
        return S_OK;
    }

    // ==================== IValueProvider ====================
    HRESULT STDMETHODCALLTYPE SetValue(LPCWSTR val) override {
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (!host->alive || !host->bridge) return UIA_E_ELEMENTNOTAVAILABLE;
        A11yAction act{};
        act.kind = A11yActionKind::SetValue;
        if (val && *val) {
            int len = WideCharToMultiByte(CP_UTF8, 0, val, -1, nullptr, 0, nullptr, nullptr);
            if (len > 1) {
                act.text_value.resize(static_cast<size_t>(len));
                int written = WideCharToMultiByte(CP_UTF8, 0, val, -1, act.text_value.data(), len, nullptr, nullptr);
                if (written > 1) {
                    act.text_value.resize(static_cast<size_t>(written - 1));
                } else {
                    act.text_value.clear();
                }
            }
        }
        return host->bridge->perform_semantic_action(m_node_id, act) ? S_OK : UIA_E_ELEMENTNOTENABLED;
    }

    HRESULT STDMETHODCALLTYPE get_Value(BSTR* ret) override {
        if (!ret) return E_POINTER;
        *ret = nullptr;
        auto host = m_host.lock();
        if (!host) {
            *ret = SysAllocString(L"");
            return S_OK;
        }
        std::lock_guard<std::mutex> lk(host->mtx);
        if (const SemanticNode* node = resolve_node_locked(host.get())) {
            const bool is_password = (node->info.role == A11yRole::PasswordField) ||
                                     ((node->info.state & A11yState_Password) != 0);
            if (is_password) {
                *ret = SysAllocString(L"");
            } else {
                const std::wstring w = utf8_to_wide_uia(node->info.value);
                *ret = SysAllocString(w.c_str());
            }
        } else {
            *ret = SysAllocString(L"");
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_IsReadOnly(BOOL* ret) override {
        if (!ret) return E_POINTER;
        *ret = FALSE;
        auto host = m_host.lock();
        if (!host) return S_OK;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (const SemanticNode* node = resolve_node_locked(host.get())) {
            *ret = ((node->info.state & A11yState_ReadOnly) != 0) ? TRUE : FALSE;
        }
        return S_OK;
    }

    // ==================== IRangeValueProvider ====================
    HRESULT STDMETHODCALLTYPE SetValue(double val) override {
        auto host = m_host.lock();
        if (!host) return UIA_E_ELEMENTNOTAVAILABLE;
        std::lock_guard<std::mutex> lk(host->mtx);
        if (!host->alive || !host->bridge) return UIA_E_ELEMENTNOTAVAILABLE;
        A11yAction act{};
        act.kind = A11yActionKind::SetRangeValue;
        act.numeric_value = val;
        return host->bridge->perform_semantic_action(m_node_id, act) ? S_OK : UIA_E_ELEMENTNOTENABLED;
    }

    HRESULT STDMETHODCALLTYPE get_Value(double* ret) override {
        if (!ret) return E_POINTER;
        auto host = m_host.lock();
        if (!host) { *ret = 0.0; return S_OK; }
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        *ret = node ? node->info.range_value : 0.0;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_Maximum(double* ret) override {
        if (!ret) return E_POINTER;
        auto host = m_host.lock();
        if (!host) { *ret = 0.0; return S_OK; }
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        *ret = node ? node->info.range_max : 0.0;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_Minimum(double* ret) override {
        if (!ret) return E_POINTER;
        auto host = m_host.lock();
        if (!host) { *ret = 0.0; return S_OK; }
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        *ret = node ? node->info.range_min : 0.0;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_LargeChange(double* ret) override {
        if (!ret) return E_POINTER;
        auto host = m_host.lock();
        if (!host) { *ret = 0.0; return S_OK; }
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        *ret = node ? (node->info.range_step * 5.0) : 0.0;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE get_SmallChange(double* ret) override {
        if (!ret) return E_POINTER;
        auto host = m_host.lock();
        if (!host) { *ret = 0.0; return S_OK; }
        std::lock_guard<std::mutex> lk(host->mtx);
        const SemanticNode* node = resolve_node_locked(host.get());
        *ret = node ? node->info.range_step : 0.0;
        return S_OK;
    }

private:
    bool is_root_locked(const UiaHostState* host) const noexcept {
        return host && host->alive && host->bridge && m_node_id == host->bridge->root_node_id();
    }

    bool is_root() const noexcept {
        auto host = m_host.lock();
        if (!host) return false;
        std::lock_guard<std::mutex> lk(host->mtx);
        return is_root_locked(host.get());
    }

    const SemanticNode* resolve_node_locked(const UiaHostState* host) const noexcept {
        if (!host || !host->alive || !host->bridge) return nullptr;
        host->bridge->ensure_a11y_tree_synced();
        return host->bridge->find_semantic_node(m_node_id);
    }

    std::atomic<LONG> m_ref{1};
    std::weak_ptr<UiaHostState> m_host;
    uint32_t m_node_id{0u};
};

UiaNodeProvider* UiaHostState::get_or_create_locked(uint32_t node_id, const std::shared_ptr<UiaHostState>& self_sp) {
    auto it = providers.find(node_id);
    if (it != providers.end()) return it->second;
    auto* p = new UiaNodeProvider(self_sp, node_id);
    providers.emplace(node_id, p);
    return p;
}

void UiaHostState::release_all_locked() {
    auto& api = uia_api();
    for (auto& [id, p] : providers) {
        if (p) {
            p->invalidate_host();
            if (api.disconnect) {
                api.disconnect(static_cast<IRawElementProviderSimple*>(p));
            }
            p->Release();
        }
    }
    providers.clear();
}

} // namespace

struct Win32UiaHost::Impl {
    std::shared_ptr<UiaHostState> state{std::make_shared<UiaHostState>()};
};

Win32UiaHost::~Win32UiaHost() {
    detach();
}

void Win32UiaHost::attach(HWND hwnd, IA11yBridge* bridge, float dpi_scale) noexcept {
    if (!bridge) {
        detach();
        return;
    }
    if (!m_impl) {
        m_impl = new Impl();
    }
    std::lock_guard<std::mutex> lk(m_impl->state->mtx);
    m_impl->state->hwnd = hwnd;
    m_impl->state->bridge = bridge;
    m_impl->state->dpi_scale = dpi_scale;
    m_impl->state->alive = true;
}

void Win32UiaHost::set_dpi_scale(float dpi_scale) noexcept {
    if (m_impl && m_impl->state) {
        std::lock_guard<std::mutex> lk(m_impl->state->mtx);
        m_impl->state->dpi_scale = dpi_scale;
    }
}

void Win32UiaHost::detach() noexcept {
    m_active = false;
    if (m_impl) {
        if (m_impl->state) {
            std::lock_guard<std::mutex> lk(m_impl->state->mtx);
            m_impl->state->alive = false;
            m_impl->state->bridge = nullptr;
            m_impl->state->release_all_locked();
        }
        delete m_impl;
        m_impl = nullptr;
    }
}

bool Win32UiaHost::handle_get_object(WPARAM wparam, LPARAM lparam, LRESULT& out_result) {
    if (static_cast<long>(lparam) != UiaRootObjectId) {
        return false;
    }
    if (!m_impl || !m_impl->state) {
        return false;
    }
    auto& api = uia_api();
    if (!api.ensure_loaded()) {
        return false;
    }
    UiaNodeProvider* root = nullptr;
    HWND target_hwnd = nullptr;
    {
        std::lock_guard<std::mutex> lk(m_impl->state->mtx);
        if (!m_impl->state->alive || !m_impl->state->bridge || !m_impl->state->hwnd) {
            return false;
        }
        m_active = true;
        m_impl->state->bridge->ensure_a11y_tree_synced();
        root = m_impl->state->get_or_create_locked(m_impl->state->bridge->root_node_id(), m_impl->state);
        target_hwnd = m_impl->state->hwnd;
        if (root) root->AddRef();
    }
    if (!root) return false;
    out_result = api.return_raw(target_hwnd, wparam, lparam, static_cast<IRawElementProviderSimple*>(root));
    root->Release();
    return true;
}

void Win32UiaHost::notify_focus_changed(uint32_t node_id) {
    if (!m_active || !m_impl || !m_impl->state) return;
    auto& api = uia_api();
    if (!api.raise_event) return;
    UiaNodeProvider* p = nullptr;
    {
        std::lock_guard<std::mutex> lk(m_impl->state->mtx);
        if (!m_impl->state->alive || !m_impl->state->bridge) return;
        p = m_impl->state->get_or_create_locked(node_id, m_impl->state);
        if (p) p->AddRef();
    }
    if (p) {
        api.raise_event(static_cast<IRawElementProviderSimple*>(p), UIA_AutomationFocusChangedEventId);
        p->Release();
    }
}

void Win32UiaHost::notify_tree_updated() {
    if (!m_active || !m_impl || !m_impl->state) return;
    auto& api = uia_api();
    std::lock_guard<std::mutex> lk(m_impl->state->mtx);
    if (!m_impl->state->alive || !m_impl->state->bridge) return;
    for (auto it = m_impl->state->providers.begin(); it != m_impl->state->providers.end(); ) {
        if (it->first != m_impl->state->bridge->root_node_id() &&
            !m_impl->state->bridge->find_semantic_node(it->first)) {
            UiaNodeProvider* p = it->second;
            it = m_impl->state->providers.erase(it);
            if (p) {
                p->invalidate_host();
                if (api.disconnect) {
                    api.disconnect(static_cast<IRawElementProviderSimple*>(p));
                }
                p->Release();
            }
        } else {
            ++it;
        }
    }
}

} // namespace ktui

#endif // defined(_WIN32)
