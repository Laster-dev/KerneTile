#if defined(__APPLE__)

#include "kernetile/text/font_engine.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace kernetile::text {
namespace {

template <typename T>
class CFRef {
public:
    CFRef() noexcept = default;
    explicit CFRef(T ref, bool retain = false) noexcept : m_ref(ref) {
        if (m_ref && retain) {
            CFRetain(m_ref);
        }
    }
    ~CFRef() {
        if (m_ref) {
            CFRelease(m_ref);
        }
    }
    CFRef(const CFRef& other) noexcept : m_ref(other.m_ref) {
        if (m_ref) {
            CFRetain(m_ref);
        }
    }
    CFRef& operator=(const CFRef& other) noexcept {
        if (this != &other) {
            if (m_ref) CFRelease(m_ref);
            m_ref = other.m_ref;
            if (m_ref) CFRetain(m_ref);
        }
        return *this;
    }
    CFRef(CFRef&& other) noexcept : m_ref(other.m_ref) {
        other.m_ref = nullptr;
    }
    CFRef& operator=(CFRef&& other) noexcept {
        if (this != &other) {
            if (m_ref) CFRelease(m_ref);
            m_ref = other.m_ref;
            other.m_ref = nullptr;
        }
        return *this;
    }

    [[nodiscard]] T get() const noexcept { return m_ref; }
    explicit operator bool() const noexcept { return m_ref != nullptr; }

private:
    T m_ref{nullptr};
};

struct Utf16Text {
    std::vector<UniChar> units;
    std::vector<size_t> byte_offsets; // size == units.size() + 1
};

Utf16Text decode_utf8_to_utf16(std::string_view text) {
    Utf16Text out;
    out.units.reserve(text.size());
    out.byte_offsets.reserve(text.size() + 1);

    size_t i = 0;
    const size_t n = text.size();
    while (i < n) {
        const size_t start = i;
        uint32_t cp = 0;
        const uint8_t b0 = static_cast<uint8_t>(text[i]);
        if (b0 < 0x80u) {
            cp = b0;
            i += 1;
        } else if ((b0 & 0xE0u) == 0xC0u && i + 1 < n &&
                   (static_cast<uint8_t>(text[i + 1]) & 0xC0u) == 0x80u) {
            cp = ((b0 & 0x1Fu) << 6u) | (static_cast<uint8_t>(text[i + 1]) & 0x3Fu);
            if (cp < 0x80u) cp = 0xFFFDu;
            i += 2;
        } else if ((b0 & 0xF0u) == 0xE0u && i + 2 < n &&
                   (static_cast<uint8_t>(text[i + 1]) & 0xC0u) == 0x80u &&
                   (static_cast<uint8_t>(text[i + 2]) & 0xC0u) == 0x80u) {
            cp = ((b0 & 0x0Fu) << 12u) |
                 ((static_cast<uint8_t>(text[i + 1]) & 0x3Fu) << 6u) |
                 (static_cast<uint8_t>(text[i + 2]) & 0x3Fu);
            if (cp < 0x800u || (cp >= 0xD800u && cp <= 0xDFFFu)) cp = 0xFFFDu;
            i += 3;
        } else if ((b0 & 0xF8u) == 0xF0u && i + 3 < n &&
                   (static_cast<uint8_t>(text[i + 1]) & 0xC0u) == 0x80u &&
                   (static_cast<uint8_t>(text[i + 2]) & 0xC0u) == 0x80u &&
                   (static_cast<uint8_t>(text[i + 3]) & 0xC0u) == 0x80u) {
            cp = ((b0 & 0x07u) << 18u) |
                 ((static_cast<uint8_t>(text[i + 1]) & 0x3Fu) << 12u) |
                 ((static_cast<uint8_t>(text[i + 2]) & 0x3Fu) << 6u) |
                 (static_cast<uint8_t>(text[i + 3]) & 0x3Fu);
            if (cp < 0x10000u || cp > 0x10FFFFu) cp = 0xFFFDu;
            i += 4;
        } else {
            cp = 0xFFFDu;
            i += 1;
        }

        if (cp <= 0xFFFFu) {
            out.byte_offsets.push_back(start);
            out.units.push_back(static_cast<UniChar>(cp));
        } else {
            cp -= 0x10000u;
            out.byte_offsets.push_back(start);
            out.units.push_back(static_cast<UniChar>(0xD800u + (cp >> 10u)));
            out.byte_offsets.push_back(start);
            out.units.push_back(static_cast<UniChar>(0xDC00u + (cp & 0x3FFu)));
        }
    }
    out.byte_offsets.push_back(n);
    return out;
}

std::string cfstring_to_utf8(CFStringRef str) {
    if (!str) return {};
    if (const char* fast = CFStringGetCStringPtr(str, kCFStringEncodingUTF8)) {
        return std::string(fast);
    }
    const CFIndex len = CFStringGetLength(str);
    const CFIndex max_bytes = CFStringGetMaximumSizeForEncoding(len, kCFStringEncodingUTF8) + 1;
    std::string out(static_cast<size_t>(std::max<CFIndex>(1, max_bytes)), '\0');
    if (CFStringGetCString(str, out.data(), max_bytes, kCFStringEncodingUTF8)) {
        out.resize(std::strlen(out.c_str()));
        return out;
    }
    return {};
}

const std::unordered_set<std::string>& available_font_families() {
    static const std::unordered_set<std::string> s_families = []() {
        std::unordered_set<std::string> set;
        CFRef<CFArrayRef> arr(CTFontManagerCopyAvailableFontFamilyNames());
        if (arr) {
            const CFIndex count = CFArrayGetCount(arr.get());
            set.reserve(static_cast<size_t>(count));
            for (CFIndex i = 0; i < count; ++i) {
                auto name = static_cast<CFStringRef>(CFArrayGetValueAtIndex(arr.get(), i));
                std::string utf8 = cfstring_to_utf8(name);
                if (!utf8.empty()) {
                    set.insert(std::move(utf8));
                }
            }
        }
        return set;
    }();
    return s_families;
}

CGFloat css_weight_to_ct_weight(uint16_t w) noexcept {
    if (w == 0) w = 400;
    if (w <= 100) return -0.80;
    if (w <= 200) return -0.60;
    if (w <= 300) return -0.40;
    if (w <= 400) return 0.0;
    if (w <= 500) return 0.23;
    if (w <= 600) return 0.30;
    if (w <= 700) return 0.40;
    if (w <= 800) return 0.56;
    return 0.62;
}

std::string trim_ascii(std::string_view sv) {
    size_t b = 0;
    size_t e = sv.size();
    while (b < e && (sv[b] == ' ' || sv[b] == '\t' || sv[b] == '"' || sv[b] == '\'')) ++b;
    while (e > b && (sv[e - 1] == ' ' || sv[e - 1] == '\t' || sv[e - 1] == '"' || sv[e - 1] == '\'')) --e;
    return std::string(sv.substr(b, e - b));
}

CFRef<CTFontRef> apply_font_traits(CTFontRef base, float size, uint16_t weight, bool italic, bool tabular_nums) {
    if (!base) return {};

    // Start from the base descriptor so traits + tabular figures can be applied cleanly
    CFRef<CTFontDescriptorRef> base_desc(CTFontCopyFontDescriptor(base));
    CFRef<CFMutableDictionaryRef> attrs(CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));

    CFRef<CFMutableDictionaryRef> traits(CFDictionaryCreateMutable(
        kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    const CGFloat ct_weight = css_weight_to_ct_weight(weight);
    CFRef<CFNumberRef> num_weight(CFNumberCreate(kCFAllocatorDefault, kCFNumberCGFloatType, &ct_weight));
    CFDictionarySetValue(traits.get(), kCTFontWeightTrait, num_weight.get());

    const CTFontSymbolicTraits sym = italic ? kCTFontTraitItalic : 0u;
    const uint32_t sym_val = sym;
    CFRef<CFNumberRef> num_sym(CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &sym_val));
    CFDictionarySetValue(traits.get(), kCTFontSymbolicTrait, num_sym.get());
    CFDictionarySetValue(attrs.get(), kCTFontTraitsAttribute, traits.get());

    if (tabular_nums) {
        // 1. Apple AAT: kNumberSpacingType (6) -> kMonospacedNumbersSelector (0)
        const int feat_type = 6;
        const int feat_sel = 0;
        CFRef<CFNumberRef> num_type(CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &feat_type));
        CFRef<CFNumberRef> num_sel(CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &feat_sel));
        const void* aat_keys[] = {kCTFontFeatureTypeIdentifierKey, kCTFontFeatureSelectorIdentifierKey};
        const void* aat_vals[] = {num_type.get(), num_sel.get()};
        CFRef<CFDictionaryRef> aat_dict(CFDictionaryCreate(
            kCFAllocatorDefault, aat_keys, aat_vals, 2,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));

        // 2. OpenType: 'tnum' = 1
        const int ot_val = 1;
        CFRef<CFNumberRef> num_ot(CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &ot_val));
        const void* ot_keys[] = {kCTFontOpenTypeFeatureTag, kCTFontOpenTypeFeatureValue};
        const void* ot_vals[] = {CFSTR("tnum"), num_ot.get()};
        CFRef<CFDictionaryRef> ot_dict(CFDictionaryCreate(
            kCFAllocatorDefault, ot_keys, ot_vals, 2,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));

        const void* arr_vals[] = {aat_dict.get(), ot_dict.get()};
        CFRef<CFArrayRef> feat_arr(CFArrayCreate(kCFAllocatorDefault, arr_vals, 2, &kCFTypeArrayCallBacks));
        CFDictionarySetValue(attrs.get(), kCTFontFeatureSettingsAttribute, feat_arr.get());
    }

    CFRef<CTFontDescriptorRef> mod_desc(
        CTFontDescriptorCreateCopyWithAttributes(base_desc.get(), attrs.get()));
    CFRef<CTFontRef> result;
    if (mod_desc) {
        result = CFRef<CTFontRef>(CTFontCreateCopyWithAttributes(base, static_cast<CGFloat>(size), nullptr, mod_desc.get()));
    }
    if (!result) {
        if (italic) {
            result = CFRef<CTFontRef>(CTFontCreateCopyWithSymbolicTraits(
                base, static_cast<CGFloat>(size), nullptr, kCTFontTraitItalic, kCTFontTraitItalic));
        }
        if (!result) {
            result = CFRef<CTFontRef>(CTFontCreateCopyWithAttributes(base, static_cast<CGFloat>(size), nullptr, nullptr));
        }
    }
    return result ? result : CFRef<CTFontRef>(base, true);
}

CFRef<CTFontRef> create_resolved_ct_font(float size, std::string_view family, uint16_t weight, bool italic, bool tabular_nums) {
    const float safe_size = std::max(1.0f, size);
    const auto& installed = available_font_families();

    CFRef<CTFontRef> base;
    if (!family.empty()) {
        // Handle comma-separated CSS font-family fallback chains (e.g. "Segoe UI, -apple-system, sans-serif")
        size_t pos = 0;
        while (pos <= family.size()) {
            const size_t comma = family.find(',', pos);
            const std::string cand = trim_ascii(
                comma == std::string_view::npos ? family.substr(pos) : family.substr(pos, comma - pos));
            if (!cand.empty()) {
                if (cand == "-apple-system" || cand == "BlinkMacSystemFont" ||
                    cand == "system-ui" || cand == "sans-serif" || cand == ".AppleSystemUIFont") {
                    base = CFRef<CTFontRef>(CTFontCreateUIFontForLanguage(
                        kCTFontUIFontSystem, static_cast<CGFloat>(safe_size), nullptr));
                    break;
                }
                if (cand == "monospace" || cand == "ui-monospace") {
                    base = CFRef<CTFontRef>(CTFontCreateUIFontForLanguage(
                        kCTFontUIFontUserFixedPitch, static_cast<CGFloat>(safe_size), nullptr));
                    break;
                }
                if (cand == "serif") {
                    const char* serif_name = installed.count("Georgia") ? "Georgia" : "Times New Roman";
                    CFRef<CFStringRef> cf_name(CFStringCreateWithCString(
                        kCFAllocatorDefault, serif_name, kCFStringEncodingUTF8));
                    if (cf_name) {
                        base = CFRef<CTFontRef>(CTFontCreateWithName(
                            cf_name.get(), static_cast<CGFloat>(safe_size), nullptr));
                    }
                    break;
                }
                if (installed.count(cand) > 0) {
                    CFRef<CFStringRef> cf_name(CFStringCreateWithCString(
                        kCFAllocatorDefault, cand.c_str(), kCFStringEncodingUTF8));
                    if (cf_name) {
                        base = CFRef<CTFontRef>(CTFontCreateWithName(
                            cf_name.get(), static_cast<CGFloat>(safe_size), nullptr));
                    }
                    break;
                }
            }
            if (comma == std::string_view::npos) break;
            pos = comma + 1;
        }
    }

    if (!base) {
        base = CFRef<CTFontRef>(CTFontCreateUIFontForLanguage(
            kCTFontUIFontSystem, static_cast<CGFloat>(safe_size), nullptr));
    }
    if (!base) {
        base = CFRef<CTFontRef>(CTFontCreateWithName(CFSTR("Helvetica Neue"), static_cast<CGFloat>(safe_size), nullptr));
    }
    return apply_font_traits(base.get(), safe_size, weight, italic, tabular_nums);
}

struct GlyphEntry {
    CFRef<CTFontRef> font;
    CGGlyph index{0};
};

class CoreTextEngine final : public ITextEngine {
public:
    CoreTextEngine() = default;

    FontMetrics get_metrics(float size, std::string_view family, uint16_t font_weight, bool italic) override {
        const uint64_t h = hash_font_key(size, family, font_weight, italic, false);
        if (auto it = m_metrics_cache.find(h); it != m_metrics_cache.end()) {
            return it->second;
        }
        CTFontRef font = get_or_create_font(size, family, font_weight, italic, false);
        FontMetrics res{size, size * 0.8f, -size * 0.2f, size * 1.2f};
        if (font) {
            const float asc = static_cast<float>(CTFontGetAscent(font));
            const float desc = static_cast<float>(CTFontGetDescent(font)); // positive in CoreText
            const float lead = static_cast<float>(CTFontGetLeading(font));
            const float lh = std::max(asc + desc + lead, size * 1.30f);
            res = FontMetrics{size, asc, -desc, lh};
        }
        if (m_metrics_cache.size() < 512) {
            m_metrics_cache.emplace(h, res);
        }
        return res;
    }

    TextLayoutResult shape_text(std::string_view text, float size, std::string_view family,
                                uint16_t font_weight, bool italic, bool tabular_nums = false) override {
        TextLayoutResult result;
        result.metrics = get_metrics(size, family, font_weight, italic);
        result.total_height = result.metrics.line_height;
        if (text.empty()) {
            result.carets.push_back({0, 0.0f});
            return result;
        }

        CTFontRef font = get_or_create_font(size, family, font_weight, italic, tabular_nums);
        if (!font) {
            result.carets.push_back({0, 0.0f});
            result.carets.push_back({text.size(), 0.0f});
            return result;
        }

        const Utf16Text u16 = decode_utf8_to_utf16(text);
        if (u16.units.empty()) {
            result.carets.push_back({0, 0.0f});
            result.carets.push_back({text.size(), 0.0f});
            return result;
        }

        CFRef<CFStringRef> cf_str(CFStringCreateWithCharactersNoCopy(
            kCFAllocatorDefault, u16.units.data(), static_cast<CFIndex>(u16.units.size()), kCFAllocatorNull));
        const void* keys[] = {kCTFontAttributeName};
        const void* vals[] = {font};
        CFRef<CFDictionaryRef> attrs(CFDictionaryCreate(
            kCFAllocatorDefault, keys, vals, 1,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
        CFRef<CFAttributedStringRef> attr_str(CFAttributedStringCreate(kCFAllocatorDefault, cf_str.get(), attrs.get()));
        CFRef<CTLineRef> line(CTLineCreateWithAttributedString(attr_str.get()));
        if (!line) {
            result.carets.push_back({0, 0.0f});
            result.carets.push_back({text.size(), 0.0f});
            return result;
        }

        const CFArrayRef runs = CTLineGetGlyphRuns(line.get());
        const CFIndex run_count = runs ? CFArrayGetCount(runs) : 0;
        const uint32_t base_font_id = canonical_font_id(font);

        std::vector<CGGlyph> glyphs;
        std::vector<CGPoint> positions;
        std::vector<CGSize> advances;
        std::vector<CFIndex> indices;

        for (CFIndex r = 0; r < run_count; ++r) {
            auto run = static_cast<CTRunRef>(CFArrayGetValueAtIndex(runs, r));
            const CFIndex count = CTRunGetGlyphCount(run);
            if (count <= 0) continue;

            CFDictionaryRef run_attrs = CTRunGetAttributes(run);
            CTFontRef run_font = run_attrs
                ? static_cast<CTFontRef>(CFDictionaryGetValue(run_attrs, kCTFontAttributeName))
                : nullptr;
            if (!run_font) run_font = font;
            const uint32_t run_font_id = (run_font == font) ? base_font_id : canonical_font_id(run_font);

            glyphs.resize(static_cast<size_t>(count));
            positions.resize(static_cast<size_t>(count));
            advances.resize(static_cast<size_t>(count));
            indices.resize(static_cast<size_t>(count));

            const CFRange full = CFRangeMake(0, count);
            CTRunGetGlyphs(run, full, glyphs.data());
            CTRunGetPositions(run, full, positions.data());
            CTRunGetAdvances(run, full, advances.data());
            CTRunGetStringIndices(run, full, indices.data());

            for (CFIndex i = 0; i < count; ++i) {
                const CFIndex str_idx = std::clamp<CFIndex>(
                    indices[static_cast<size_t>(i)], 0, static_cast<CFIndex>(u16.units.size()));
                GlyphPlacement gp{};
                gp.glyph_id = remember(run_font, run_font_id, glyphs[static_cast<size_t>(i)]);
                gp.x = static_cast<float>(positions[static_cast<size_t>(i)].x);
                gp.y = result.metrics.ascender - static_cast<float>(positions[static_cast<size_t>(i)].y);
                gp.advance_x = static_cast<float>(advances[static_cast<size_t>(i)].width);
                gp.cluster = u16.byte_offsets[static_cast<size_t>(str_idx)];
                result.glyphs.push_back(gp);
            }
        }

        double trailing_ws = CTLineGetTrailingWhitespaceWidth(line.get());
        double typo_w = CTLineGetTypographicBounds(line.get(), nullptr, nullptr, nullptr);
        result.total_width = static_cast<float>(typo_w + trailing_ws);
        // Ensure total_width covers last glyph advance if CoreText folded trailing spaces
        if (!result.glyphs.empty()) {
            float max_right = 0.0f;
            for (const auto& g : result.glyphs) {
                max_right = std::max(max_right, g.x + g.advance_x);
            }
            result.total_width = std::max(result.total_width, max_right);
        }

        // Compute caret x-positions at grapheme boundaries
        const auto stops = grapheme_boundaries_from_u16(cf_str.get(), u16);
        result.carets.reserve(stops.size());
        size_t u16_cursor = 0;
        for (const size_t byte : stops) {
            while (u16_cursor < u16.units.size() && u16.byte_offsets[u16_cursor] < byte) {
                ++u16_cursor;
            }
            const CGFloat offset_x = CTLineGetOffsetForStringIndex(
                line.get(), static_cast<CFIndex>(u16_cursor), nullptr);
            result.carets.push_back({byte, static_cast<float>(offset_x)});
        }

        if (tabular_nums) {
            enforce_tabular_digits(result, text, font);
        }
        return result;
    }

    FontRasterResult rasterize_glyph(uint32_t id, float size, bool enable_stem_darkening) override {
        return rasterize_glyph_subpixel(id, size, 0.0f, enable_stem_darkening);
    }

    FontRasterResult rasterize_glyph_subpixel(uint32_t id, float size, float subpixel_x, bool) override {
        GlyphEntry entry{};
        if (id >= glyph_marker) {
            const uint32_t slot = id - glyph_marker;
            if (slot >= m_glyphs.size()) return {};
            entry = m_glyphs[slot];
        } else {
            CTFontRef sys_font = get_or_create_font(size, "", 400, false, false);
            if (!sys_font) return {};
            UniChar ch[2]{};
            CFIndex ch_len = 0;
            if (id <= 0xFFFFu) {
                ch[0] = static_cast<UniChar>(id);
                ch_len = 1;
            } else if (id <= 0x10FFFFu) {
                const uint32_t cp = id - 0x10000u;
                ch[0] = static_cast<UniChar>(0xD800u + (cp >> 10u));
                ch[1] = static_cast<UniChar>(0xDC00u + (cp & 0x3FFu));
                ch_len = 2;
            } else {
                return {};
            }
            CGGlyph glyphs[2]{};
            if (!CTFontGetGlyphsForCharacters(sys_font, ch, glyphs, ch_len)) {
                return {};
            }
            entry.font = CFRef<CTFontRef>(sys_font, true);
            entry.index = glyphs[0];
        }

        if (!entry.font) return {};
        CFRef<CTFontRef> sized_font;
        const float safe_size = std::max(1.0f, size);
        if (std::fabs(static_cast<float>(CTFontGetSize(entry.font.get())) - safe_size) > 0.01f) {
            sized_font = CFRef<CTFontRef>(CTFontCreateCopyWithAttributes(
                entry.font.get(), static_cast<CGFloat>(safe_size), nullptr, nullptr));
        } else {
            sized_font = entry.font;
        }
        if (!sized_font) return {};

        const CGRect bbox = CTFontGetBoundingRectsForGlyphs(
            sized_font.get(), kCTFontOrientationHorizontal, &entry.index, nullptr, 1);
        if (bbox.size.width <= 0.0 || bbox.size.height <= 0.0) {
            return {};
        }

        const int32_t left = static_cast<int32_t>(std::floor(bbox.origin.x)) - 1;
        const int32_t bottom = static_cast<int32_t>(std::floor(bbox.origin.y)) - 1;
        const int32_t right = static_cast<int32_t>(std::ceil(bbox.origin.x + bbox.size.width + subpixel_x)) + 1;
        const int32_t top = static_cast<int32_t>(std::ceil(bbox.origin.y + bbox.size.height)) + 1;

        const int32_t w = right - left;
        const int32_t h = top - bottom;
        if (w <= 0 || h <= 0 || w > 2048 || h > 2048) {
            return {};
        }

        FontRasterResult result;
        result.width = static_cast<uint32_t>(w);
        result.height = static_cast<uint32_t>(h);
        result.bearing_x = left;
        result.bearing_y = top;
        result.r8_bitmap.assign(static_cast<size_t>(w) * static_cast<size_t>(h), 0);

        CFRef<CGContextRef> ctx(CGBitmapContextCreate(
            result.r8_bitmap.data(),
            static_cast<size_t>(w),
            static_cast<size_t>(h),
            8,
            static_cast<size_t>(w),
            nullptr,
            kCGImageAlphaOnly));
        if (!ctx) return {};

        CGContextSetShouldAntialias(ctx.get(), true);
        CGContextSetAllowsAntialiasing(ctx.get(), true);
        CGContextSetAllowsFontSmoothing(ctx.get(), true);
        CGContextSetShouldSmoothFonts(ctx.get(), true);
        CGContextSetAllowsFontSubpixelPositioning(ctx.get(), true);
        CGContextSetShouldSubpixelPositionFonts(ctx.get(), true);
        CGContextSetAlpha(ctx.get(), 1.0);

        const CGPoint draw_pos = CGPointMake(-static_cast<CGFloat>(left) + static_cast<CGFloat>(subpixel_x), -static_cast<CGFloat>(bottom));
        CTFontDrawGlyphs(sized_font.get(), &entry.index, &draw_pos, 1, ctx.get());
        return result;
    }

private:
    static constexpr uint32_t glyph_marker = 1u << 31;

    static uint64_t hash_font_key(float size, std::string_view family, uint16_t weight, bool italic, bool tabular) noexcept {
        uint32_t sb = 0;
        std::memcpy(&sb, &size, sizeof(sb));
        uint64_t h = 0xcbf29ce484222325ULL;
        auto mix = [&h](uint64_t v) noexcept {
            h ^= v;
            h *= 0x100000001b3ULL;
        };
        mix((static_cast<uint64_t>(sb) << 32u) |
            (static_cast<uint64_t>(weight) << 2u) |
            (italic ? 2u : 0u) |
            (tabular ? 1u : 0u));
        for (unsigned char c : family) mix(c);
        return h;
    }

    bool register_font_memory(std::string_view family_alias, std::span<const uint8_t> font_bytes) override {
        if (font_bytes.empty()) return false;
        CFRef<CFDataRef> data(CFDataCreate(kCFAllocatorDefault, font_bytes.data(), static_cast<CFIndex>(font_bytes.size())));
        if (!data) return false;
        CFRef<CGDataProviderRef> provider(CGDataProviderCreateWithCFData(data.get()));
        if (!provider) return false;
        CFRef<CGFontRef> cg_font(CGFontCreateWithDataProvider(provider.get()));
        if (!cg_font) return false;
        CFErrorRef err = nullptr;
        const bool ok = CTFontManagerRegisterGraphicsFont(cg_font.get(), &err);
        if (err) CFRelease(err);
        if (!ok) return false;
        m_registered_cg_fonts.push_back(cg_font);
        CFRef<CTFontRef> probe(CTFontCreateWithGraphicsFont(cg_font.get(), 16.0, nullptr, nullptr));
        if (probe && !family_alias.empty()) {
            CFRef<CFStringRef> real_fam(CTFontCopyFamilyName(probe.get()));
            std::string fam_utf8 = cfstring_to_utf8(real_fam.get());
            if (!fam_utf8.empty()) {
                m_custom_family_aliases[std::string(family_alias)] = std::move(fam_utf8);
            }
        }
        m_font_cache.clear();
        m_metrics_cache.clear();
        return true;
    }

    CTFontRef get_or_create_font(float size, std::string_view family, uint16_t weight, bool italic, bool tabular) {
        std::string_view resolved_family = family;
        if (!family.empty()) {
            if (auto alias_it = m_custom_family_aliases.find(std::string(family)); alias_it != m_custom_family_aliases.end()) {
                resolved_family = alias_it->second;
            }
        }
        const uint64_t key = hash_font_key(size, resolved_family, weight, italic, tabular);
        if (auto it = m_font_cache.find(key); it != m_font_cache.end()) {
            return it->second.get();
        }
        CFRef<CTFontRef> font = create_resolved_ct_font(size, resolved_family, weight, italic, tabular);
        if (m_font_cache.size() >= 256) {
            m_font_cache.clear();
            m_tab_advance_cache.clear();
        }
        auto [it, _] = m_font_cache.emplace(key, std::move(font));
        return it->second.get();
    }

    uint32_t canonical_font_id(CTFontRef font) {
        if (!font) return 0;
        CFRef<CFStringRef> ps_name(CTFontCopyPostScriptName(font));
        std::string key = cfstring_to_utf8(ps_name.get());
        const long size_q = std::lround(static_cast<double>(CTFontGetSize(font)) * 100.0);
        key.push_back('@');
        key += std::to_string(size_q);
        auto [it, inserted] = m_canonical_font_ids.try_emplace(
            std::move(key), static_cast<uint32_t>(m_canonical_font_ids.size() + 1u));
        return it->second;
    }

    uint32_t remember(CTFontRef font, uint32_t font_id, CGGlyph index) {
        const uint64_t key = (static_cast<uint64_t>(font_id) << 16u) | static_cast<uint64_t>(index);
        auto it = m_glyph_lookup.find(key);
        if (it != m_glyph_lookup.end() && it->second < m_glyphs.size()) {
            return glyph_marker + it->second;
        }
        const uint32_t slot = static_cast<uint32_t>(m_glyphs.size());
        m_glyphs.push_back(GlyphEntry{CFRef<CTFontRef>(font, true), index});
        m_glyph_lookup[key] = slot;
        return glyph_marker + slot;
    }

    static std::vector<size_t> grapheme_boundaries_from_u16(CFStringRef cf_str, const Utf16Text& u16) {
        std::vector<size_t> stops;
        if (!cf_str || u16.units.empty()) {
            stops.push_back(0);
            return stops;
        }
        const CFIndex len = CFStringGetLength(cf_str);
        CFIndex i = 0;
        while (i < len) {
            stops.push_back(u16.byte_offsets[static_cast<size_t>(i)]);
            const CFRange r = CFStringGetRangeOfComposedCharactersAtIndex(cf_str, i);
            i = (r.length > 0) ? (r.location + r.length) : (i + 1);
        }
        stops.push_back(u16.byte_offsets.back());
        return stops;
    }

    float get_tabular_digit_advance(CTFontRef font) {
        const uint64_t fkey = reinterpret_cast<uintptr_t>(font);
        if (auto it = m_tab_advance_cache.find(fkey); it != m_tab_advance_cache.end()) {
            return it->second;
        }
        UniChar digits[10]{'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};
        CGGlyph glyphs[10]{};
        CGSize advs[10]{};
        float max_w = 0.0f;
        if (CTFontGetGlyphsForCharacters(font, digits, glyphs, 10)) {
            CTFontGetAdvancesForGlyphs(font, kCTFontOrientationHorizontal, glyphs, advs, 10);
            for (int i = 0; i < 10; ++i) {
                max_w = std::max(max_w, static_cast<float>(advs[i].width));
            }
        }
        if (m_tab_advance_cache.size() >= 256) {
            m_tab_advance_cache.clear();
        }
        m_tab_advance_cache.emplace(fkey, max_w);
        return max_w;
    }

    void enforce_tabular_digits(TextLayoutResult& result, std::string_view text, CTFontRef font) {
        if (!font || result.glyphs.empty()) return;
        const float tab_w = get_tabular_digit_advance(font);
        if (tab_w <= 0.0f) return;

        float shift = 0.0f;
        for (size_t i = 0; i < result.glyphs.size(); ++i) {
            auto& g = result.glyphs[i];
            g.x += shift;
            const size_t c = g.cluster;
            const bool is_single_ascii_digit =
                c < text.size() &&
                text[c] >= '0' && text[c] <= '9' &&
                (i + 1 >= result.glyphs.size() || result.glyphs[i + 1].cluster != c);
            if (is_single_ascii_digit) {
                const float adv = std::max(tab_w, g.advance_x);
                const float delta = adv - g.advance_x;
                if (std::fabs(delta) > 1e-4f) {
                    g.x += delta * 0.5f;
                    g.advance_x = adv;
                    shift += delta;
                }
            }
        }
        if (std::fabs(shift) > 1e-4f) {
            result.total_width = std::max(0.0f, result.total_width + shift);
            // Recompute caret stops cleanly from glyph advances
            size_t gi = 0;
            float running_x = 0.0f;
            for (auto& caret : result.carets) {
                while (gi < result.glyphs.size() && result.glyphs[gi].cluster < caret.byte) {
                    running_x += result.glyphs[gi].advance_x;
                    ++gi;
                }
                caret.x = running_x;
            }
        }
    }

public:
    ~CoreTextEngine() override {
        m_glyphs.clear();
        m_glyph_lookup.clear();
        m_font_cache.clear();
        for (const auto& cg : m_registered_cg_fonts) {
            if (cg) {
                CFErrorRef err = nullptr;
                CTFontManagerUnregisterGraphicsFont(cg.get(), &err);
                if (err) CFRelease(err);
            }
        }
        m_registered_cg_fonts.clear();
    }

private:

    std::unordered_map<uint64_t, CFRef<CTFontRef>> m_font_cache;
    std::vector<CFRef<CGFontRef>> m_registered_cg_fonts;
    std::unordered_map<std::string, std::string> m_custom_family_aliases;
    std::unordered_map<std::string, uint32_t> m_canonical_font_ids;
    std::unordered_map<uint64_t, FontMetrics> m_metrics_cache;
    std::unordered_map<uint64_t, float> m_tab_advance_cache;
    std::vector<GlyphEntry> m_glyphs;
    std::unordered_map<uint64_t, uint32_t> m_glyph_lookup;
};

} // namespace

std::unique_ptr<ITextEngine> create_text_engine() {
    return std::make_unique<CoreTextEngine>();
}

std::vector<size_t> grapheme_boundaries(std::string_view text) {
    if (text.empty()) return {0};
    const Utf16Text u16 = decode_utf8_to_utf16(text);
    if (u16.units.empty()) return {0, text.size()};
    CFRef<CFStringRef> cf_str(CFStringCreateWithCharactersNoCopy(
        kCFAllocatorDefault, u16.units.data(), static_cast<CFIndex>(u16.units.size()), kCFAllocatorNull));
    std::vector<size_t> stops;
    const CFIndex len = CFStringGetLength(cf_str.get());
    CFIndex i = 0;
    while (i < len) {
        stops.push_back(u16.byte_offsets[static_cast<size_t>(i)]);
        const CFRange r = CFStringGetRangeOfComposedCharactersAtIndex(cf_str.get(), i);
        i = (r.length > 0) ? (r.location + r.length) : (i + 1);
    }
    stops.push_back(text.size());
    return stops;
}

} // namespace kernetile::text

#endif // defined(__APPLE__)
