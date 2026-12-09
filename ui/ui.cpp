#include "ui.hpp"

#include "assets.hpp"
#include "imgui_internal.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <charconv>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <type_traits>
#include <unordered_map>

namespace ui {
namespace detail {

struct BindEntry {
    std::shared_ptr<State<Binding>> binding;
    std::shared_ptr<bool> active;
    std::weak_ptr<State<bool>> target;
    std::weak_ptr<Flags> owner;
};

struct Json {
    enum class Kind { Null, Bool, Number, Text, Array, Object };
    Kind kind = Kind::Null;
    bool boolean = false;
    double number = 0.0;
    std::string text;
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> fields;

    const Json* find(const std::string& key) const {
        for (const auto& field : fields)
            if (field.first == key)
                return &field.second;
        return nullptr;
    }
};

struct Persisted {
    std::string key;
    std::function<bool()> alive;
    std::function<void(std::string&)> write;
    std::function<bool(const Json&)> read;
    std::function<void()> reset;
};

struct Registry {
    std::vector<std::weak_ptr<BindEntry>> bindings;
    std::weak_ptr<BindEntry> listening;
    std::vector<Persisted> persisted;
    std::unordered_map<std::string, int> keys;
};

struct Frame {
    LibraryData* lib = nullptr;
    WindowData* window = nullptr;
    ImDrawList* dl = nullptr;
    float scale = 1.0f;
    float alpha = 1.0f;
    int depth = 0;
    bool enabled = true;
    bool interactive = true;
    float bleedLeft = 0.0f;
    float bleedRight = 0.0f;
    float bleedBottom = 0.0f;
    float reveal = -1.0f;
};

struct Node {
    std::shared_ptr<Flags> flags;
    virtual ~Node() = default;
    virtual float draw(Frame& f, ImVec2 pos, float width) = 0;
};

struct GroupData {
    std::shared_ptr<Registry> registry;
    std::string path;
    std::vector<std::shared_ptr<Node>> nodes;
    std::vector<std::unique_ptr<Group>> groups;
};

struct SectionData {
    std::shared_ptr<GroupData> body;
    std::vector<std::shared_ptr<GroupData>> panes;
    std::vector<std::unique_ptr<Group>> paneGroups;
    std::vector<std::string> paneLabels;
    std::shared_ptr<State<int>> pane = std::make_shared<State<int>>();
    std::string title;
    int column = -1;
    bool fullWidth = false;
    bool framed = true;
    bool visible = true;
    float height = -1.0f;
    float stretch = 0.0f;
    int slot = -1;
    int placed = -1;
    int seen = -1;
    ImVec2 shown = {0.0f, 0.0f};
    ImVec2 layout = {0.0f, 0.0f};
    float layoutWidth = 0.0f;
};

struct PageData {
    std::shared_ptr<Registry> registry;
    std::string path;
    std::vector<std::unique_ptr<Section>> sections;
    std::vector<std::shared_ptr<SectionData>> data;
    std::string label;
    Icon icon = Icon::None;
    float scroll = 0.0f;
    float scrollTarget = 0.0f;
    float contentHeight = 0.0f;
    float thumbTop = 0.0f;
    float thumbSize = 0.0f;
    float trail = 0.0f;
    std::vector<int> order;
    int drag = -1;
    ImVec2 grab = {0.0f, 0.0f};
    ImVec2 extent = {0.0f, 0.0f};
};

struct TabData {
    std::shared_ptr<Registry> registry;
    std::string path;
    std::vector<std::unique_ptr<Page>> pages;
    std::vector<std::shared_ptr<PageData>> data;
    std::shared_ptr<State<int>> selected = std::make_shared<State<int>>();
    std::string label;
    bool implicitPage = false;
};

struct WindowData {
    LibraryData* lib = nullptr;
    WindowConfig config;
    std::string path;
    std::vector<std::unique_ptr<Tab>> tabs;
    std::vector<std::shared_ptr<TabData>> data;
    std::shared_ptr<State<int>> selected = std::make_shared<State<int>>();
    std::shared_ptr<GroupData> panelBody;
    std::function<void()> closed;
    Color accent;
    bool customAccent = false;
    bool implicitTab = false;
    bool panel = false;
    bool placed = false;
    ImVec2 position = {0.0f, 0.0f};
    ImVec2 size = {0.0f, 0.0f};
    ImVec2 shownSize = {0.0f, 0.0f};
    float visibility = 0.0f;
    float bodyHeight = -1.0f;
    int shownTab = 0;
    int shownPage = 0;
    float fade = 1.0f;
    bool fadingOut = false;
    ImVec2 dragRaw = {0.0f, 0.0f};
    bool dragging = false;
    bool settled = true;

    bool card() const {
        return implicitTab || !config.tabStrip;
    }
};

struct Toast {
    Notification note;
    float age = 0.0f;
    float shown = 0.0f;
    float y = 0.0f;
    float from = 0.0f;
    float to = 0.0f;
    float glide = 1.0f;
    bool placed = false;
};

struct AnimSlot {
    float value = 0.0f;
    int frame = 0;
};

struct FontSet {
    float scale = 1.0f;
    ImFont* regular = nullptr;
    ImFont* bold = nullptr;
};

struct LibraryData {
    LibraryConfig config;
    Fonts fonts;
    std::vector<FontSet> fontSets;
    std::shared_ptr<Registry> registry = std::make_shared<Registry>();
    std::vector<std::unique_ptr<Window>> windows;
    std::vector<std::unique_ptr<Panel>> panels;
    std::vector<std::shared_ptr<WindowData>> data;
    std::vector<Toast> toasts;
    WatermarkConfig watermark;
    bool hasWatermark = false;
    std::unordered_map<ImGuiID, AnimSlot> anims;
    std::string tooltip;
    std::string tooltipTitle;
    std::string lastTooltip;
    float tooltipTime = 0.0f;
    bool tooltips = true;
    bool confirmScary = true;
    bool noteHandle = false;
    ImVec2 noteAnchor = {-1.0f, -1.0f};
    double effectTime = 0.0;
    double time = 0.0;
    float dt = 0.0f;
    int frame = 0;
    bool ready = false;
    bool ownsRegular = false;
    bool ownsBold = false;
    bool fitted = false;
    bool patched = false;
};

namespace {

constexpr unsigned int freetypeMonoHinting = 1u << 4;
constexpr unsigned int freetypeMonochrome = 1u << 7;

constexpr float rowHeight = 15.0f;
constexpr float checkSize = 9.0f;
constexpr float frameSide = 9.0f;
constexpr float titleBand = 22.0f;
constexpr float tabHeight = 24.0f;
constexpr float subtabHeight = 28.0f;
constexpr float pageMargin = 6.0f;
constexpr float sectionTitleRoom = 7.0f;
constexpr float paneTabHeight = 16.0f;
constexpr float swatchWidth = 20.0f;
constexpr float swatchHeight = 10.0f;
constexpr float listRowHeight = 14.0f;
constexpr float lineHeight = 12.0f;
constexpr float accentButtonRows[16][3] = {
    {0.629f, 0.600f, 0.508f}, {0.987f, 1.336f, 1.803f}, {1.013f, 1.027f, 0.918f}, {1.000f, 1.000f, 0.852f},
    {1.000f, 0.964f, 0.770f}, {0.982f, 0.918f, 0.705f}, {0.946f, 0.882f, 0.656f}, {0.933f, 0.864f, 0.623f},
    {0.893f, 0.836f, 0.623f}, {0.879f, 0.809f, 0.574f}, {0.830f, 0.791f, 0.607f}, {0.817f, 0.773f, 0.541f},
    {0.754f, 0.736f, 0.656f}, {0.741f, 0.718f, 0.590f}, {0.616f, 0.709f, 0.852f}, {0.585f, 0.645f, 0.721f}};

float snap(const Frame& f, float value) {
    return std::floor(value * f.scale + 0.5f);
}

Color mix(const Color& a, const Color& b, float t) {
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

Color shade(const Color& c, float k) {
    return {std::min(c.r * k, 1.0f), std::min(c.g * k, 1.0f), std::min(c.b * k, 1.0f), c.a};
}

void toHsv(const Color& c, float& h, float& s, float& v) {
    const float hi = std::max({c.r, c.g, c.b});
    const float lo = std::min({c.r, c.g, c.b});
    const float span = hi - lo;
    v = hi;
    s = hi > 0.0f ? span / hi : 0.0f;
    if (span <= 0.0f)
        h = 0.0f;
    else if (hi == c.r)
        h = (c.g - c.b) / span / 6.0f;
    else if (hi == c.g)
        h = ((c.b - c.r) / span + 2.0f) / 6.0f;
    else
        h = ((c.r - c.g) / span + 4.0f) / 6.0f;
    h -= std::floor(h);
}

Color fromHsv(float h, float s, float v, float a) {
    h = (h - std::floor(h)) * 6.0f;
    const int sector = std::min(int(h), 5);
    const float part = h - float(sector);
    const float p = v * (1.0f - s);
    const float q = v * (1.0f - s * part);
    const float u = v * (1.0f - s * (1.0f - part));
    switch (sector) {
    case 0: return {v, u, p, a};
    case 1: return {q, v, p, a};
    case 2: return {p, v, u, a};
    case 3: return {p, q, v, a};
    case 4: return {u, p, v, a};
    default: return {v, p, q, a};
    }
}

Color tone(const Color& accent, float kr, float kg, float kb) {
    constexpr Color reference = {0.878f, 0.431f, 0.239f, 1.0f};
    return retint({std::min(reference.r * kr, 1.0f), std::min(reference.g * kg, 1.0f), std::min(reference.b * kb, 1.0f), accent.a}, reference, accent);
}

Color grey(float v) {
    return {v / 255.0f, v / 255.0f, v / 255.0f, 1.0f};
}

ImU32 pack(const Color& c, float alpha) {
    return ImGui::ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, c.a * alpha));
}

ImU32 ink(const Frame& f, const Color& c) {
    return pack(c, f.alpha);
}

const Theme& theme(const Frame& f) {
    return f.lib->config.theme;
}

Color accentOf(const Frame& f) {
    return f.window && f.window->customAccent ? f.window->accent : theme(f).accent;
}

ImFont* regularFont(const Frame& f) {
    return f.lib->fonts.regular ? f.lib->fonts.regular : ImGui::GetFont();
}

ImFont* boldFont(const Frame& f) {
    return f.lib->fonts.bold ? f.lib->fonts.bold : regularFont(f);
}

ImVec2 measure(ImFont* font, const char* begin, const char* end = nullptr) {
    return font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, begin, end);
}

void fill(const Frame& f, ImVec2 a, ImVec2 b, const Color& c) {
    f.dl->AddRectFilled(a, b, ink(f, c));
}

void fillV(const Frame& f, ImVec2 a, ImVec2 b, const Color& top, const Color& bottom) {
    const ImU32 t = ink(f, top);
    const ImU32 u = ink(f, bottom);
    f.dl->AddRectFilledMultiColor(a, b, t, t, u, u);
}

void fillH(const Frame& f, ImVec2 a, ImVec2 b, const Color& left, const Color& right) {
    const ImU32 l = ink(f, left);
    const ImU32 r = ink(f, right);
    f.dl->AddRectFilledMultiColor(a, b, l, r, r, l);
}

void outline(const Frame& f, ImVec2 a, ImVec2 b, const Color& c) {
    const float t = snap(f, 1.0f);
    fill(f, a, {b.x, a.y + t}, c);
    fill(f, {a.x, b.y - t}, b, c);
    fill(f, {a.x, a.y + t}, {a.x + t, b.y - t}, c);
    fill(f, {b.x - t, a.y + t}, {b.x, b.y - t}, c);
}

const assets::GlyphPatch* findPatch(const Frame& f, ImFont* font, char symbol) {
    const LibraryData& lib = *f.lib;
    const bool bold = font == lib.fonts.bold;
    if (!lib.patched || lib.config.scale != 1.0f || (bold ? !lib.ownsBold : font != lib.fonts.regular || !lib.ownsRegular))
        return nullptr;
    for (const assets::GlyphPatch& patch : assets::glyphPatches)
        if (patch.bold == bold && patch.symbol == symbol)
            return &patch;
    return nullptr;
}

void drawPatch(const Frame& f, const assets::GlyphPatch& patch, ImVec2 pos, ImU32 colour) {
    for (int y = 0; y < patch.height; ++y) {
        int x = 0;
        while (x < patch.width) {
            if (patch.rows[y * patch.width + x] != '#') {
                ++x;
                continue;
            }
            int run = 1;
            while (x + run < patch.width && patch.rows[y * patch.width + x + run] == '#')
                ++run;
            f.dl->AddRectFilled({pos.x + float(x), pos.y + float(y)}, {pos.x + float(x + run), pos.y + float(y + 1)}, colour);
            x += run;
        }
    }
}

void plainText(const Frame& f, ImFont* font, ImVec2 pos, const Color& c, const char* begin, const char* end = nullptr) {
    if (!end)
        end = begin + std::strlen(begin);
    const float t = snap(f, 1.0f);
    const bool outlined = f.enabled && std::max({c.r, c.g, c.b}) >= 0.45f;
    const ImU32 dark = pack({0.0f, 0.0f, 0.0f, 1.0f}, f.alpha * c.a);
    const ImU32 lit = ink(f, c);
    bool patched = false;
    for (const char* p = begin; p < end && !patched; ++p)
        patched = findPatch(f, font, *p) != nullptr;
    const auto stroke = [&](float dx, float dy, ImU32 colour) {
        if (!patched) {
            f.dl->AddText(font, font->FontSize, {pos.x + dx, pos.y + dy}, colour, begin, end);
            return;
        }
        float x = pos.x + dx;
        const char* run = begin;
        for (const char* p = begin;; ++p) {
            const assets::GlyphPatch* patch = p < end ? findPatch(f, font, *p) : nullptr;
            if (p < end && !patch)
                continue;
            if (p > run) {
                f.dl->AddText(font, font->FontSize, {x, pos.y + dy}, colour, run, p);
                x += font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, run, p).x;
            }
            if (p == end)
                break;
            drawPatch(f, *patch, {x + (patch->bold ? 0.0f : t), pos.y + dy + float(11 + patch->top)}, colour);
            x += float(patch->width + 1);
            run = p + 1;
        }
    };
    if (outlined)
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy)
                if (dx != 0 || dy != 0)
                    stroke(float(dx) * t, float(dy) * t, dark);
    stroke(0.0f, 0.0f, lit);
}

void text(const Frame& f, ImFont* font, ImVec2 pos, const Color& c, const char* begin, const char* end = nullptr) {
    plainText(f, font, {pos.x - snap(f, 1.0f), pos.y}, c, begin, end);
}

void textCentred(const Frame& f, ImFont* font, float left, float right, float y, const Color& c, const std::string& value) {
    const float width = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, value.c_str()).x;
    plainText(f, font, {std::floor((left + right - width) * 0.5f), y}, c, value.c_str());
}

void text(const Frame& f, ImFont* font, ImVec2 pos, const Color& c, const std::string& value) {
    text(f, font, pos, c, value.c_str(), value.c_str() + value.size());
}

void textRight(const Frame& f, ImFont* font, float right, float y, const Color& c, const std::string& value) {
    text(f, font, {right + snap(f, 2.0f) - measure(font, value.c_str()).x, y}, c, value);
}

std::string fit(ImFont* font, const std::string& value, float width) {
    if (measure(font, value.c_str()).x <= width)
        return value;
    std::string out = value;
    while (!out.empty() && measure(font, (out + "...").c_str()).x > width)
        out.pop_back();
    return out + "...";
}

std::vector<std::string> wrap(ImFont* font, const std::string& value, float width) {
    std::vector<std::string> lines;
    std::string line;
    std::size_t at = 0;
    while (at <= value.size()) {
        std::size_t stop = value.find_first_of(" \n", at);
        if (stop == std::string::npos)
            stop = value.size();
        const std::string word = value.substr(at, stop - at);
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && measure(font, candidate.c_str()).x > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
        if (stop < value.size() && value[stop] == '\n') {
            lines.push_back(line);
            line.clear();
        }
        at = stop + 1;
    }
    if (!line.empty() || lines.empty())
        lines.push_back(line);
    return lines;
}

const assets::IconBitmap* findIcon(Icon icon) {
    for (const assets::IconBitmap& bitmap : assets::icons)
        if (bitmap.icon == icon)
            return &bitmap;
    return nullptr;
}

ImVec2 iconSize(const Frame& f, Icon icon) {
    const assets::IconBitmap* bitmap = findIcon(icon);
    return bitmap ? ImVec2(snap(f, float(bitmap->width)), snap(f, float(bitmap->height))) : ImVec2(0.0f, 0.0f);
}

void drawIcon(const Frame& f, Icon icon, ImVec2 pos, const Color& top, const Color& bottom) {
    const assets::IconBitmap* bitmap = findIcon(icon);
    if (!bitmap)
        return;
    const float unit = f.scale;
    if (bitmap->toned) {
        const auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
        const float base = 0.299f * bottom.r + 0.587f * bottom.g + 0.114f * bottom.b;
        for (int y = 0; y < bitmap->height; ++y)
            for (int x = 0; x < bitmap->width; ++x) {
                const char* cell = bitmap->pixels + (y * bitmap->width + x) * 2;
                const float luma = float(digit(cell[0]) * 16 + digit(cell[1])) / 255.0f;
                if (luma <= 0.0f)
                    continue;
                const Color c = luma <= base ? shade(bottom, luma / std::max(base, 0.001f)) : mix(bottom, {1.0f, 1.0f, 1.0f, 1.0f}, (luma - base) / std::max(1.0f - base, 0.001f));
                const ImVec2 a(std::floor(pos.x + x * unit), std::floor(pos.y + y * unit));
                f.dl->AddRectFilled(a, {std::floor(pos.x + (x + 1) * unit), std::floor(pos.y + (y + 1) * unit)}, pack(c, f.alpha));
            }
        return;
    }
    for (int y = 0; y < bitmap->height; ++y) {
        const Color rowColor = mix(top, bottom, bitmap->height > 1 ? float(y) / float(bitmap->height - 1) : 0.0f);
        int x = 0;
        while (x < bitmap->width) {
            const char level = bitmap->pixels[y * bitmap->width + x];
            int run = 1;
            while (x + run < bitmap->width && bitmap->pixels[y * bitmap->width + x + run] == level)
                ++run;
            if (level != ' ') {
                const float coverage = float(level <= '9' ? level - '0' : level - 'a' + 10) / 15.0f;
                const ImVec2 a(std::floor(pos.x + x * unit), std::floor(pos.y + y * unit));
                const ImVec2 b(std::floor(pos.x + (x + run) * unit), std::floor(pos.y + (y + 1) * unit));
                f.dl->AddRectFilled(a, b, pack(rowColor, f.alpha * coverage));
            }
            x += run;
        }
    }
}

void drawIcon(const Frame& f, Icon icon, ImVec2 pos, const Color& c) {
    drawIcon(f, icon, pos, c, c);
}

float animate(const Frame& f, ImGuiID id, float target, float duration) {
    AnimSlot& slot = f.lib->anims[id];
    if (slot.frame == 0)
        slot.value = target;
    slot.frame = f.lib->frame;
    if (!theme(f).animations) {
        slot.value = target;
        return target;
    }
    const float speed = std::max(theme(f).animationSpeed, 0.01f);
    const float step = duration > 0.0f ? f.lib->dt * speed / duration : 1.0f;
    if (slot.value < target)
        slot.value = std::min(slot.value + step, target);
    else
        slot.value = std::max(slot.value - step, target);
    return slot.value;
}

float approach(const Frame& f, ImGuiID id, float target, float rate) {
    AnimSlot& slot = f.lib->anims[id];
    if (slot.frame == 0)
        slot.value = target;
    slot.frame = f.lib->frame;
    if (!theme(f).animations) {
        slot.value = target;
        return target;
    }
    const float k = 1.0f - std::exp(-rate * f.lib->dt * std::max(theme(f).animationSpeed, 0.01f));
    slot.value += (target - slot.value) * k;
    if (std::fabs(target - slot.value) < 0.001f)
        slot.value = target;
    return slot.value;
}

struct Hit {
    bool hovered = false;
    bool held = false;
    bool clicked = false;
    bool rightClicked = false;
};

Hit hit(const Frame& f, const char* id, ImVec2 a, ImVec2 b) {
    Hit result;
    if (!f.enabled || !f.interactive || b.x - a.x < 1.0f || b.y - a.y < 1.0f)
        return result;
    ImGui::SetCursorScreenPos(a);
    result.clicked = ImGui::InvisibleButton(id, {b.x - a.x, b.y - a.y});
    result.hovered = ImGui::IsItemHovered();
    result.held = ImGui::IsItemActive();
    result.rightClicked = result.hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    return result;
}

float highlight(const Frame& f, float x, float width) {
    const float margin = snap(f, 52.0f);
    const float sigma = snap(f, 18.0f);
    const double cycle = (f.lib->effectTime - 1.58) / 2.5;
    const float centre = -margin + (width + 2.0f * margin) * float(cycle - std::floor(cycle));
    return std::exp(-(x - centre) * (x - centre) / (2.0f * sigma * sigma));
}

float ripple(const Frame& f, float x) {
    return 0.5f + 0.5f * std::sin(float(std::fmod(3.5 * f.lib->effectTime, 6.283185307179586)) - 0.0712f * x / f.scale + 0.937f);
}

void accentLine(const Frame& f, ImVec2 a, float width, bool underline = false) {
    if (width <= 0.0f)
        return;
    const Color accent = accentOf(f);
    const Color white = {1.0f, 1.0f, 1.0f, 1.0f};
    const float t = snap(f, 1.0f);
    const ImVec2 b(a.x + width, a.y + t);
    if (!theme(f).shimmer) {
        fill(f, a, b, accent);
    } else {
        const float step = snap(f, 4.0f);
        const auto level = [&](float x) { return mix(accent, white, std::min(1.0f, 0.14f + 0.28f * ripple(f, x) + 0.42f * highlight(f, x, width))); };
        for (float x = 0.0f; x < width; x += step) {
            const float next = std::min(x + step, width);
            fillH(f, {a.x + x, a.y}, {a.x + next, b.y}, level(x), level(next));
        }
    }
    if (underline)
        fill(f, {a.x, b.y}, {b.x, b.y + t}, tone(accent, 0.232f, 0.136f, 0.0f));
}

void drawFrame(const Frame& f, ImVec2 a, ImVec2 b, float band, bool ruled) {
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    outline(f, a, b, th.frameEdge);
    outline(f, {a.x + t, a.y + t}, {b.x - t, b.y - t}, th.outline);
    outline(f, {a.x + 2 * t, a.y + 2 * t}, {b.x - 2 * t, b.y - 2 * t}, th.frameLine);
    const float side = snap(f, frameSide);
    const float top = snap(f, band) + 3 * t;
    fill(f, {a.x + 3 * t, a.y + 3 * t}, {b.x - 3 * t, a.y + top}, th.frameFill);
    fill(f, {a.x + 3 * t, b.y - side + 2 * t}, {b.x - 3 * t, b.y - 3 * t}, th.frameFill);
    fill(f, {a.x + 3 * t, a.y + top}, {a.x + side - 2 * t, b.y - side + 2 * t}, th.frameFill);
    fill(f, {b.x - side + 2 * t, a.y + top}, {b.x - 3 * t, b.y - side + 2 * t}, th.frameFill);
    const ImVec2 ia(a.x + side - 2 * t, a.y + top);
    const ImVec2 ib(b.x - side + 2 * t, b.y - side + 2 * t);
    fill(f, {ia.x, ia.y + t}, {ia.x + t, ib.y}, th.frameLine);
    fill(f, {ib.x - t, ia.y + t}, {ib.x, ib.y}, th.frameLine);
    fill(f, {ia.x, ib.y - t}, {ib.x, ib.y}, th.frameLine);
    if (ruled)
        fill(f, {ia.x, ia.y}, {ib.x, ia.y + t}, th.frameLine);
    outline(f, {ia.x + t, ia.y + (ruled ? t : 0.0f)}, {ib.x - t, ib.y - t}, th.outline);
}

void waveTitle(const Frame& f, ImVec2 pos, const std::string& title, bool wave, float amplitude) {
    ImFont* font = boldFont(f);
    const Theme& th = theme(f);
    const Color accent = accentOf(f);
    const Color white = {1.0f, 1.0f, 1.0f, 1.0f};
    const float width = measure(font, title.c_str()).x;
    const float clock = float(std::fmod(3.5 * f.lib->effectTime, 6.283185307179586));
    float x = pos.x;
    for (std::size_t i = 0; i < title.size(); ++i) {
        const char* glyph = title.c_str() + i;
        const float advance = measure(font, glyph, glyph + 1).x;
        float drop = 0.0f;
        Color c = th.text;
        if (wave) {
            const float swing = std::sin(clock - 0.6f * float(i) + 0.794f);
            drop = std::floor(amplitude * swing * f.scale + 0.5f);
            c = mix(mix(accent, white, 0.5f + 0.5f * swing), white, 0.93f * highlight(f, x - pos.x + advance * 0.5f, width));
        }
        text(f, font, {x, pos.y + drop}, c, glyph, glyph + 1);
        x += advance;
    }
}

void drawSwatch(const Frame& f, ImVec2 a, ImVec2 b, const Color& value) {
    const float t = snap(f, 1.0f);
    const Color solid = {value.r, value.g, value.b, 1.0f};
    if (value.a < 0.999f) {
        const float cell = snap(f, 5.0f);
        for (float y = a.y; y < b.y; y += cell)
            for (float x = a.x; x < b.x; x += cell) {
                const bool odd = (int((x - a.x) / cell) + int((y - a.y) / cell)) % 2 == 1;
                fill(f, {x, y}, {std::min(x + cell, b.x), std::min(y + cell, b.y)}, odd ? grey(90.0f) : grey(140.0f));
            }
    }
    f.dl->AddRectFilledMultiColor(a, b, pack(shade(solid, 1.08f), f.alpha * value.a), pack(shade(solid, 1.08f), f.alpha * value.a), pack(shade(solid, 0.82f), f.alpha * value.a), pack(shade(solid, 0.82f), f.alpha * value.a));
    outline(f, a, b, {0.0f, 0.0f, 0.0f, 0.28f});
    fill(f, {a.x, b.y}, {b.x, b.y + t}, {0.0f, 0.0f, 0.0f, 0.35f});
}

void drawButton(const Frame& f, ImVec2 a, ImVec2 b, float hover, bool disabled) {
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    if (disabled) {
        fill(f, {a.x + t, a.y + t}, {b.x - t, a.y + 2 * t}, grey(33.0f));
        fillV(f, {a.x + t, a.y + 2 * t}, {b.x - t, b.y - 2 * t}, shade(th.control, 0.84f), shade(th.control, 0.72f));
        fill(f, {a.x + t, b.y - 2 * t}, {b.x - t, b.y - t}, grey(12.0f));
        return;
    }
    const Color base = mix(th.control, shade(th.control, 1.3f), hover);
    const float split = a.y + 2 * t + std::floor((b.y - a.y - 3 * t) * 0.6f);
    fill(f, a, b, th.outline);
    fill(f, {a.x + t, a.y + t}, {b.x - t, a.y + 2 * t}, mix(shade(base, 1.64f), grey(54.0f), 0.5f));
    fillV(f, {a.x + t, a.y + 2 * t}, {b.x - t, split}, shade(base, 1.03f), shade(base, 0.91f));
    fillV(f, {a.x + t, split}, {b.x - t, b.y - t}, shade(base, 0.86f), shade(base, 0.70f));
}

void drawAccentButton(const Frame& f, ImVec2 a, ImVec2 b, const Color& accent, float hover) {
    const float t = snap(f, 1.0f);
    fill(f, {a.x - 3 * t, a.y - 2 * t}, {b.x + 3 * t, b.y + 2 * t}, tone(accent, 0.156f, 0.136f, 0.13f));
    fill(f, {a.x - t, a.y}, {b.x + t, b.y}, tone(accent, 0.27f, 0.11f, 0.0f));
    const float rows = (b.y - a.y) / 16.0f;
    for (int i = 0; i < 16; ++i) {
        const float* k = accentButtonRows[i];
        const Color row = tone(accent, k[0], k[1], k[2]);
        fill(f, {a.x, std::floor(a.y + rows * float(i))}, {b.x, std::floor(a.y + rows * float(i + 1))}, mix(row, {1.0f, 1.0f, 1.0f, 1.0f}, 0.1f * hover));
    }
    fill(f, a, {a.x + t, b.y}, {0.0f, 0.0f, 0.0f, 0.22f});
    fill(f, {b.x - t, a.y}, b, {0.0f, 0.0f, 0.0f, 0.4f});
}

void drawField(const Frame& f, ImVec2 a, ImVec2 b, float hover, bool disabled) {
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    Frame g = f;
    if (disabled)
        g.alpha = f.alpha * 0.45f;
    const Color base = mix(th.field, shade(th.field, 1.04f), hover);
    const float lift = 1.0f + 0.27f * hover;
    fill(g, a, b, th.outline);
    fill(g, {a.x + t, a.y + t}, {b.x - t, b.y - t}, shade(th.field, 1.34f * lift));
    fill(g, {a.x + t, a.y + t}, {b.x - t, a.y + 2 * t}, shade(th.field, 1.44f * lift));
    fillV(g, {a.x + 2 * t, a.y + 2 * t}, {b.x - 2 * t, b.y - 2 * t}, base, shade(base, 0.78f));
}

void drawWell(const Frame& f, ImVec2 a, ImVec2 b) {
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    fill(f, a, b, th.outline);
    fill(f, {a.x + t, a.y + t}, {b.x - t, b.y - t}, th.well);
}

void drawListFrame(const Frame& f, ImVec2 a, ImVec2 b) {
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    fill(f, a, b, shade(th.field, 1.34f));
    fill(f, {a.x + t, a.y + t}, {b.x - t, b.y - t}, th.well);
}

const char* keyName(ImGuiKey key) {
    switch (key) {
    case ImGuiKey_None: return "NONE";
    case ImGuiKey_Insert: return "INS";
    case ImGuiKey_Delete: return "DEL";
    case ImGuiKey_CapsLock: return "CAPS";
    case ImGuiKey_Space: return "SPACE";
    case ImGuiKey_PageUp: return "PGUP";
    case ImGuiKey_PageDown: return "PGDN";
    case ImGuiKey_Home: return "HOME";
    case ImGuiKey_End: return "END";
    case ImGuiKey_Enter: return "ENTER";
    case ImGuiKey_Tab: return "TAB";
    case ImGuiKey_Backspace: return "BKSP";
    case ImGuiKey_LeftShift: return "SHIFT";
    case ImGuiKey_RightShift: return "RSHIFT";
    case ImGuiKey_LeftCtrl: return "CTRL";
    case ImGuiKey_RightCtrl: return "RCTRL";
    case ImGuiKey_LeftAlt: return "ALT";
    case ImGuiKey_RightAlt: return "RALT";
    case ImGuiKey_MouseLeft: return "M1";
    case ImGuiKey_MouseRight: return "M2";
    case ImGuiKey_MouseMiddle: return "M3";
    case ImGuiKey_MouseX1: return "M4";
    case ImGuiKey_MouseX2: return "M5";
    default: break;
    }
    return ImGui::GetKeyName(key);
}

std::string keyLabel(ImGuiKey key) {
    std::string name = keyName(key);
    for (char& c : name)
        c = char(std::toupper(static_cast<unsigned char>(c)));
    return "[" + name + "]";
}

ImGuiKey pressedKey() {
    for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; ++key) {
        const ImGuiKey k = static_cast<ImGuiKey>(key);
        if (k == ImGuiKey_MouseLeft || k == ImGuiKey_MouseRight || k == ImGuiKey_MouseWheelX || k == ImGuiKey_MouseWheelY)
            continue;
        if (k >= ImGuiKey_ReservedForModCtrl && k <= ImGuiKey_ReservedForModSuper)
            continue;
        if (ImGui::IsKeyPressed(k, false))
            return k;
    }
    return ImGuiKey_None;
}

float drawGroup(Frame& f, GroupData& group, ImVec2 pos, float width) {
    float y = pos.y;
    for (const std::shared_ptr<Node>& node : group.nodes) {
        if (!node->flags->visible)
            continue;
        Frame inner = f;
        inner.enabled = f.enabled && node->flags->enabled;
        ImGui::PushID(node.get());
        y += node->draw(inner, {pos.x, y}, width);
        ImGui::PopID();
    }
    return y - pos.y;
}

struct PopupScope {
    bool open = false;
    Frame frame;
};

PopupScope beginPopup(const Frame& f, const char* id, ImVec2 pos, ImVec2 size, bool sideways = false) {
    PopupScope scope;
    const ImGuiID key = ImGui::GetID(id) + 0x9E3779B9u;
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {1.0f, 1.0f});
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    scope.open = ImGui::BeginPopup(id, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(4);
    AnimSlot& slot = f.lib->anims[key];
    if (!scope.open) {
        slot.value = 0.0f;
        slot.frame = f.lib->frame;
        return scope;
    }
    if (slot.frame != f.lib->frame - 1)
        slot.value = 0.0f;
    slot.frame = f.lib->frame;
    const Theme& th = theme(f);
    const float speed = th.animations ? std::max(th.animationSpeed, 0.01f) : 1000.0f;
    slot.value = std::min(slot.value + f.lib->dt * speed / (sideways ? 0.11f : 0.095f), 1.0f);
    const float eased = 1.0f - (1.0f - slot.value) * (1.0f - slot.value) * (1.0f - slot.value);
    scope.frame = f;
    scope.frame.dl = ImGui::GetWindowDrawList();
    scope.frame.enabled = true;
    const float t = snap(f, 1.0f);
    const ImVec2 b(pos.x + size.x, pos.y + size.y);
    const ImVec2 reach(sideways ? std::floor(b.x - size.x * eased) : pos.x, sideways ? pos.y : pos.y);
    const ImVec2 limit(sideways ? b.x : b.x, sideways ? b.y : std::ceil(pos.y + size.y * eased));
    ImGui::PushClipRect(reach, limit, false);
    fill(scope.frame, pos, b, th.outline);
    fill(scope.frame, {pos.x + t, pos.y + t}, {b.x - t, b.y - t}, th.frameLine);
    fillV(scope.frame, {pos.x + 2 * t, pos.y + 2 * t}, {b.x - 2 * t, b.y - 2 * t}, th.popup, th.panelBottom);
    if (eased < 1.0f) {
        const ImVec2 edgeA = sideways ? ImVec2(reach.x, pos.y) : ImVec2(pos.x, limit.y - t);
        const ImVec2 edgeB = sideways ? ImVec2(reach.x + t, b.y) : ImVec2(b.x, limit.y);
        fill(scope.frame, edgeA, edgeB, th.outline);
    }
    return scope;
}

void endPopup() {
    ImGui::PopClipRect();
    ImGui::EndPopup();
}

struct LabelNode : Node {
    std::string value;
    bool dim = true;
    bool bold = false;
    bool compact = false;
    bool valueDim = false;

    float draw(Frame& f, ImVec2 pos, float width) override {
        ImFont* font = bold ? boldFont(f) : regularFont(f);
        const Theme& th = theme(f);
        const float t = snap(f, 1.0f);
        const Color c = !f.enabled ? th.textDisabled : dim ? th.textDim : th.text;
        const float valueWidth = value.empty() ? 0.0f : measure(regularFont(f), value.c_str()).x;
        const std::vector<std::string> lines = value.empty() ? wrap(font, flags->label, width) : std::vector<std::string>{fit(font, flags->label, width - valueWidth)};
        float y = pos.y + (bold ? 0.0f : t);
        for (const std::string& line : lines) {
            text(f, font, {pos.x, y}, c, line);
            y += snap(f, lineHeight);
        }
        if (!value.empty())
            textRight(f, regularFont(f), pos.x + width, pos.y + t, !f.enabled || valueDim ? th.textDisabled : th.text, value);
        return snap(f, bold ? 14.0f : compact ? lineHeight : rowHeight) + snap(f, lineHeight) * float(lines.size() - 1);
    }
};

struct SeparatorNode : Node {
    bool accent = false;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const float t = snap(f, 1.0f);
        if (accent) {
            accentLine(f, {pos.x - t, pos.y}, width + 2 * t);
            return snap(f, 3.0f);
        }
        fill(f, {pos.x - t, pos.y + snap(f, 5.0f)}, {pos.x + width + t, pos.y + snap(f, 6.0f)}, theme(f).frameLine);
        return snap(f, 7.0f);
    }
};

struct SpacingNode : Node {
    float height = 0.0f;

    float draw(Frame& f, ImVec2, float) override {
        return snap(f, height);
    }
};

struct HeadingNode : Node {
    Icon icon = Icon::Person;
    std::string subtitle;

    float draw(Frame& f, ImVec2 pos, float) override {
        const Theme& th = theme(f);
        const Color accent = accentOf(f);
        const float t = snap(f, 1.0f);
        drawIcon(f, icon, {pos.x - t, pos.y + snap(f, 6.0f)}, mix(accent, {1.0f, 1.0f, 1.0f, 1.0f}, 0.55f), accent);
        const float left = icon == Icon::None ? pos.x - t : pos.x + snap(f, 22.0f);
        plainText(f, boldFont(f), {left + t, pos.y}, th.text, flags->label.c_str());
        plainText(f, regularFont(f), {left + t, pos.y + snap(f, 13.0f)}, th.textDim, subtitle.c_str());
        return snap(f, 28.0f);
    }
};

struct ImageNode : Node {
    ImageConfig config;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const ImVec2 size(snap(f, config.size.x), snap(f, config.size.y));
        const ImVec2 b(pos.x + size.x, pos.y + size.y);
        drawWell(f, pos, b);
        if (config.texture != ImTextureID{})
            f.dl->AddImage(config.texture, {pos.x + f.scale, pos.y + f.scale}, {b.x - f.scale, b.y - f.scale}, {0.0f, 0.0f}, {1.0f, 1.0f}, pack({1.0f, 1.0f, 1.0f, 1.0f}, f.alpha));
        const float left = b.x + snap(f, 8.0f);
        float y = pos.y;
        if (!config.title.empty()) {
            text(f, boldFont(f), {left, y}, th.text, config.title);
            y += snap(f, 13.0f);
        }
        for (const auto& row : config.rows) {
            text(f, regularFont(f), {left, y}, th.textDim, row.first);
            textRight(f, regularFont(f), pos.x + width, y, th.text, row.second);
            y += snap(f, 13.0f);
        }
        return std::max(size.y, y - pos.y) + snap(f, 4.0f);
    }
};

struct CanvasNode : Node {
    CanvasConfig config;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const float t = snap(f, 1.0f);
        const float top = pos.y + snap(f, 2.0f);
        const ImVec2 a(pos.x - t, top);
        const ImVec2 b(pos.x + width + t, top + snap(f, config.height));
        const ImVec2 inner(a.x + t, a.y + t);
        const ImVec2 innerEnd(b.x - t, b.y - t);
        drawListFrame(f, a, b);
        CanvasInput input;
        if (config.interactive && f.enabled && f.interactive && innerEnd.x - inner.x >= 1.0f && innerEnd.y - inner.y >= 1.0f) {
            ImGuiIO& io = ImGui::GetIO();
            ImGui::SetCursorScreenPos(inner);
            ImGui::InvisibleButton("canvas", {innerEnd.x - inner.x, innerEnd.y - inner.y}, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
            const bool active = ImGui::IsItemActive();
            input.hovered = ImGui::IsItemHovered();
            input.dragging = active && ImGui::IsMouseDown(ImGuiMouseButton_Left);
            input.rightDragging = active && !input.dragging && ImGui::IsMouseDown(ImGuiMouseButton_Right);
            if (input.dragging || input.rightDragging)
                input.delta = {io.MouseDelta.x, io.MouseDelta.y};
            input.doubleClicked = input.hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
            if (input.hovered && io.MouseWheel != 0.0f) {
                input.wheel = io.MouseWheel;
                io.MouseWheel = 0.0f;
            }
            if (input.hovered || active)
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (input.hovered && f.lib->tooltips && (!config.tooltip.empty() || !config.tooltipTitle.empty())) {
                f.lib->tooltip = config.tooltip;
                f.lib->tooltipTitle = config.tooltipTitle;
            }
        }
        if (config.draw) {
            ImDrawList* dl = f.dl;
            const int first = dl->VtxBuffer.Size;
            Frame solid = f;
            solid.alpha = 1.0f;
            dl->PushClipRect(inner, innerEnd, true);
            config.draw(Canvas(&solid, inner, innerEnd, input));
            dl->PopClipRect();
            if (f.alpha < 1.0f)
                for (int i = first; i < dl->VtxBuffer.Size; ++i) {
                    ImU32& col = dl->VtxBuffer[i].col;
                    const float faded = float((col >> IM_COL32_A_SHIFT) & 0xFFu) * std::max(f.alpha, 0.0f);
                    col = (col & ~IM_COL32_A_MASK) | (ImU32(faded + 0.5f) << IM_COL32_A_SHIFT);
                }
        }
        return snap(f, config.height) + snap(f, 6.0f);
    }
};

struct ButtonNode : Node {
    std::vector<ButtonConfig> buttons;
    std::vector<std::shared_ptr<Flags>> states;
    std::vector<float> armed;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const Color accent = accentOf(f);
        const float t = snap(f, 1.0f);
        const float gap = snap(f, 4.0f);
        const float total = width + 2 * t;
        const int count = int(buttons.size());
        const float each = std::floor((total - gap * float(count - 1)) / float(count));
        armed.resize(buttons.size(), 0.0f);
        float x = pos.x - t;
        for (int i = 0; i < count; ++i) {
            const float w = i == count - 1 ? pos.x + width + t - x : each;
            const ImVec2 a(x, pos.y + snap(f, 2.0f));
            const ImVec2 b(x + w, a.y + snap(f, 16.0f));
            Frame inner = f;
            inner.enabled = f.enabled && states[i]->enabled && states[i]->visible;
            ImGui::PushID(i);
            const Hit h = hit(inner, "button", a, b);
            const float hover = animate(f, ImGui::GetID("hover"), h.held ? -0.4f : h.hovered ? 1.0f : 0.0f, 0.08f);
            ImGui::PopID();
            armed[std::size_t(i)] = std::max(armed[std::size_t(i)] - f.lib->dt, 0.0f);
            const bool asking = armed[std::size_t(i)] > 0.0f;
            const std::string label = asking ? std::string("you sure?") : states[i]->label;
            if (states[i]->visible) {
                if (buttons[i].style == ButtonStyle::Accent && inner.enabled) {
                    drawAccentButton(f, {a.x + t, a.y}, b, accent, std::max(hover, 0.0f));
                    const ImVec2 size = measure(regularFont(f), label.c_str());
                    plainText(f, regularFont(f), {std::floor((a.x + b.x - size.x) * 0.5f), a.y + t}, mix(th.text, {1.0f, 1.0f, 1.0f, 1.0f}, 0.4f), label.c_str());
                } else {
                    drawButton(f, a, b, std::max(hover, 0.0f), !inner.enabled);
                    textCentred(f, regularFont(f), a.x, b.x, a.y + t, !inner.enabled ? th.textDisabled : asking ? mix(th.text, accent, 0.5f) : th.buttonText, label);
                }
            }
            if (h.clicked) {
                if (buttons[i].scary && f.lib->confirmScary && !asking) {
                    armed[std::size_t(i)] = 3.0f;
                } else {
                    armed[std::size_t(i)] = 0.0f;
                    if (buttons[i].onClick)
                        buttons[i].onClick();
                }
            }
            x += w + gap;
        }
        return snap(f, 19.0f);
    }
};

struct ProgressNode : Node {
    std::shared_ptr<State<float>> state;
    bool showPercent = true;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const Color accent = accentOf(f);
        const float t = snap(f, 1.0f);
        const float fraction = approach(f, ImGui::GetID("fill"), std::clamp(state->value, 0.0f, 1.0f), 9.0f);
        text(f, regularFont(f), {pos.x, pos.y + t}, th.textDim, state->label);
        if (showPercent) {
            char buffer[16];
            std::snprintf(buffer, sizeof buffer, "%d%%", int(state->value * 100.0f + 0.5f));
            textRight(f, regularFont(f), pos.x + width, pos.y + t, th.textDim, buffer);
        }
        const ImVec2 a(pos.x - t, pos.y + snap(f, 15.0f));
        const ImVec2 b(pos.x + width + t, a.y + snap(f, 8.0f));
        fill(f, a, b, th.outline);
        fill(f, {a.x + t, a.y + t}, {b.x - t, b.y - t}, shade(th.field, 1.56f));
        fill(f, {a.x + 2 * t, a.y + 2 * t}, {b.x - 2 * t, b.y - 2 * t}, grey(10.0f));
        const float end = a.x + 2 * t + std::floor((b.x - a.x - 4 * t) * fraction + 0.001f);
        if (end > a.x + 2 * t)
            fillH(f, {a.x + 2 * t, a.y + 2 * t}, {end, b.y - 2 * t}, tone(accent, 0.737f, 0.691f, 0.607f), tone(accent, 1.098f, 1.073f, 0.77f));
        return snap(f, 23.0f);
    }
};

template <class T>
struct SliderNode : Node {
    std::shared_ptr<State<T>> state;
    T low{};
    T high{};
    T step{};
    std::string format;
    SliderStyle style = SliderStyle::Line;
    bool buttons = false;
    bool showRange = false;
    bool valueBelow = false;
    bool fillFromZero = false;

    std::string print(T value) const {
        char buffer[64];
        std::snprintf(buffer, sizeof buffer, format.c_str(), value);
        return buffer;
    }

    T quantize(double value) const {
        const double unit = step > T{} ? double(step) : (std::is_integral_v<T> ? 1.0 : 0.0);
        if (unit > 0.0)
            value = double(low) + std::round((value - double(low)) / unit) * unit;
        value = std::clamp(value, double(low), double(high));
        return static_cast<T>(std::is_integral_v<T> ? std::llround(value) : value);
    }

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const Color accent = accentOf(f);
        const float t = snap(f, 1.0f);
        const bool bar = style == SliderStyle::Bar;
        Frame g = f;
        if (!f.enabled)
            g.alpha *= 0.45f;
        text(g, regularFont(f), {pos.x, pos.y + t}, th.textDim, state->label);
        if (!bar && !valueBelow)
            textRight(g, regularFont(f), pos.x + width, pos.y + t, th.text, print(state->value));

        const float inset = buttons ? snap(f, 17.0f) : 0.0f;
        const float trackTop = pos.y + snap(f, bar ? 15.0f : buttons ? 19.0f : 17.0f);
        const float trackHeight = snap(f, !bar ? 2.0f : buttons ? 12.0f : 10.0f);
        const ImVec2 a(pos.x + inset, trackTop);
        const ImVec2 b(pos.x + width - inset, trackTop + trackHeight);
        const double range = double(high) - double(low);

        const Hit h = hit(f, "track", {a.x, pos.y + snap(f, 13.0f)}, {b.x, b.y + snap(f, 4.0f)});
        if (h.held && range > 0.0) {
            const float ratio = std::clamp((ImGui::GetIO().MousePos.x - a.x) / std::max(b.x - a.x, 1.0f), 0.0f, 1.0f);
            state->assign(quantize(double(low) + double(ratio) * range));
        }
        if (buttons) {
            const Hit minus = hit(f, "minus", {pos.x, trackTop - snap(f, 4.0f)}, {pos.x + inset - 2 * t, b.y + snap(f, 4.0f)});
            const Hit plus = hit(f, "plus", {b.x + 2 * t, trackTop - snap(f, 4.0f)}, {pos.x + width, b.y + snap(f, 4.0f)});
            const double unit = step > T{} ? double(step) : (std::is_integral_v<T> ? 1.0 : range / 100.0);
            if (minus.clicked)
                state->assign(quantize(double(state->value) - unit));
            if (plus.clicked)
                state->assign(quantize(double(state->value) + unit));
            const float cy = pos.y + snap(f, 21.0f);
            const Color mc = state->value <= low ? th.textDisabled : minus.hovered ? th.text : th.textDim;
            const Color pc = state->value >= high ? th.textDisabled : plus.hovered ? th.text : th.textDim;
            const float px = pos.x + width - snap(f, 9.0f);
            fill(g, {pos.x + snap(f, 2.0f), cy - t}, {pos.x + snap(f, 11.0f), cy + 2 * t}, th.outline);
            fill(g, {px - t, cy - t}, {px + snap(f, 8.0f), cy + 2 * t}, th.outline);
            fill(g, {px + snap(f, 2.0f), cy - snap(f, 4.0f)}, {px + snap(f, 5.0f), cy + snap(f, 5.0f)}, th.outline);
            fill(g, {pos.x + snap(f, 3.0f), cy}, {pos.x + snap(f, 10.0f), cy + t}, mc);
            fill(g, {px, cy}, {px + snap(f, 7.0f), cy + t}, pc);
            fill(g, {px + snap(f, 3.0f), cy - snap(f, 3.0f)}, {px + snap(f, 4.0f), cy + snap(f, 4.0f)}, pc);
        }

        const float target = range > 0.0 ? float((double(state->value) - double(low)) / range) : 0.0f;
        const float shown = approach(f, ImGui::GetID("fill"), target, 35.0f);
        const float span = b.x - a.x;
        float from = a.x;
        float to = a.x + std::floor(span * shown + 0.001f);
        if (fillFromZero && low < T{} && high > T{}) {
            const float zero = a.x + std::floor(span * float(-double(low) / range) + 0.001f);
            from = std::min(zero, to);
            to = std::max(zero, to);
        }
        fill(g, {a.x - t, a.y - t}, {b.x + t, b.y + t}, shade(th.field, 1.5f));
        fill(g, a, b, th.well);
        if (to > from) {
            if (!bar) {
                const Color rim = tone(accent, 0.34f, 0.27f, 0.1f);
                fill(g, {from, a.y - t}, {to, a.y}, rim);
                fill(g, {from, b.y}, {to, b.y + t}, rim);
            }
            fillH(g, {from, a.y}, {to, b.y}, tone(accent, 0.665f, 0.645f, 0.475f), tone(accent, 1.134f, 1.073f, 0.754f));
            if (bar && to < b.x)
                fill(g, {to, a.y}, {to + t, b.y}, tone(accent, 0.34f, 0.0f, 0.0f));
        }
        float height = bar ? 30.0f : 25.0f;
        if (bar) {
            const std::string value = print(state->value);
            const ImVec2 size = measure(regularFont(f), value.c_str());
            plainText(g, regularFont(f), {std::floor((a.x + b.x - size.x) * 0.5f), a.y - (buttons ? t : 2 * t)}, th.text, value.c_str());
            if (buttons)
                height = 32.0f;
        } else if (buttons) {
            height = 32.0f;
        }
        if (showRange) {
            const float rangeY = pos.y + snap(f, buttons ? 24.0f : 22.0f);
            text(g, regularFont(f), {pos.x + inset, rangeY}, th.textDisabled, print(low));
            textRight(g, regularFont(f), pos.x + width - inset, rangeY, th.textDisabled, print(high));
            height = buttons ? 38.0f : 36.0f;
        }
        if (valueBelow && !bar) {
            const std::string value = print(state->value);
            const float half = std::ceil(measure(regularFont(f), value.c_str()).x * 0.5f);
            const float centre = std::clamp(a.x + std::floor(span * shown + 0.001f), a.x + half - t, b.x - half + t);
            textCentred(g, regularFont(f), centre - half, centre + half, pos.y + snap(f, buttons ? 24.0f : 22.0f), th.text, value);
            height = buttons ? 38.0f : 36.0f;
        }
        return snap(f, height);
    }
};

struct DropdownNode : Node {
    std::shared_ptr<State<int>> single;
    std::shared_ptr<State<std::vector<int>>> multi;
    std::vector<std::string> items;

    bool chosen(int index) const {
        if (single)
            return single->value == index;
        return std::find(multi->value.begin(), multi->value.end(), index) != multi->value.end();
    }

    std::string summary() const {
        if (single)
            return single->value >= 0 && single->value < int(items.size()) ? items[single->value] : std::string("none");
        std::string out;
        for (int index : multi->value)
            if (index >= 0 && index < int(items.size()))
                out += (out.empty() ? "" : ", ") + items[index];
        return out.empty() ? std::string("nothing") : out;
    }

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const Color accent = accentOf(f);
        const float t = snap(f, 1.0f);
        const ImVec2 a(pos.x - t, pos.y + snap(f, 2.0f));
        const ImVec2 b(pos.x + width + t, a.y + snap(f, 16.0f));
        const Hit h = hit(f, "box", a, b);
        const bool open = ImGui::IsPopupOpen("list");
        drawField(f, a, b, 0.0f, !f.enabled);
        if (open)
            outline(f, a, b, shade(accent, 0.8f));
        const float labelWidth = measure(regularFont(f), flags->label.c_str()).x;
        text(f, regularFont(f), {a.x + snap(f, 8.0f), a.y + t}, f.enabled ? th.textDim : th.textDisabled, flags->label);
        const float valueRight = b.x - snap(f, 21.0f);
        const float room = valueRight - (a.x + snap(f, 15.0f) + labelWidth);
        textRight(f, regularFont(f), valueRight, a.y + t, f.enabled ? th.text : th.textDisabled, fit(regularFont(f), summary(), room));
        drawIcon(f, open ? Icon::CaretUp : Icon::Caret, {b.x - snap(f, 12.0f), a.y + snap(f, 7.0f)}, f.enabled ? shade(th.textDim, 0.82f) : th.textDisabled);
        if (h.clicked)
            ImGui::OpenPopup("list");
        const float rows = float(std::max<std::size_t>(items.size(), 1));
        const ImVec2 size(width, rows * snap(f, listRowHeight) + snap(f, 6.0f));
        PopupScope popup = beginPopup(f, "list", {a.x, b.y - t}, {b.x - a.x, size.y});
        if (popup.open) {
            Frame& p = popup.frame;
            float y = b.y + snap(f, 2.0f);
            for (int i = 0; i < int(items.size()); ++i) {
                ImGui::PushID(i);
                const ImVec2 ra(a.x + 2 * t, y);
                const ImVec2 rb(b.x - 2 * t, y + snap(f, listRowHeight));
                const Hit row = hit(p, "row", ra, rb);
                if (row.hovered)
                    fill(p, ra, rb, {1.0f, 1.0f, 1.0f, 0.045f});
                text(p, regularFont(f), {ra.x + snap(f, 6.0f), y}, chosen(i) ? mix(accent, th.text, 0.15f) : row.hovered ? th.text : th.textDim, items[i]);
                if (row.clicked) {
                    if (single) {
                        single->assign(i);
                        ImGui::CloseCurrentPopup();
                    } else {
                        std::vector<int> next = multi->value;
                        const auto found = std::find(next.begin(), next.end(), i);
                        if (found == next.end())
                            next.push_back(i);
                        else
                            next.erase(found);
                        std::sort(next.begin(), next.end());
                        multi->assign(next);
                    }
                }
                ImGui::PopID();
                y += snap(f, listRowHeight);
            }
            endPopup();
        }
        return snap(f, 21.0f);
    }
};

void colorPopup(const Frame& f, const char* id, ImVec2 anchor, State<Color>& state) {
    const float t = snap(f, 1.0f);
    const ImVec2 size(snap(f, 176.0f), snap(f, 152.0f));
    PopupScope popup = beginPopup(f, id, anchor, size);
    if (!popup.open)
        return;
    Frame& p = popup.frame;
    const Theme& th = theme(f);
    Color value = state.value;
    float hue = 0.0f;
    float sat = 0.0f;
    float val = 0.0f;
    ImGui::ColorConvertRGBtoHSV(value.r, value.g, value.b, hue, sat, val);
    ImGuiStorage* storage = ImGui::GetStateStorage();
    const ImGuiID hueKey = ImGui::GetID("hue");
    if (sat < 0.001f || val < 0.001f)
        hue = storage->GetFloat(hueKey, hue);
    const float pad = snap(f, 7.0f);
    const ImVec2 origin(anchor.x + pad, anchor.y + pad);
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "#%02X%02X%02X", int(value.r * 255.0f + 0.5f), int(value.g * 255.0f + 0.5f), int(value.b * 255.0f + 0.5f));
    drawWell(p, origin, {origin.x + snap(f, 138.0f), origin.y + snap(f, 16.0f)});
    text(p, regularFont(f), {origin.x + snap(f, 6.0f), origin.y + t}, th.text, buffer);
    drawSwatch(p, {origin.x + snap(f, 143.0f), origin.y}, {origin.x + snap(f, 162.0f), origin.y + snap(f, 16.0f)}, value);

    const ImVec2 sa(origin.x, origin.y + snap(f, 21.0f));
    const ImVec2 sb(sa.x + snap(f, 138.0f), sa.y + snap(f, 92.0f));
    float r = 0.0f;
    float g = 0.0f;
    float bl = 0.0f;
    ImGui::ColorConvertHSVtoRGB(hue, 1.0f, 1.0f, r, g, bl);
    const ImU32 white = pack({1.0f, 1.0f, 1.0f, 1.0f}, p.alpha);
    const ImU32 pure = pack({r, g, bl, 1.0f}, p.alpha);
    p.dl->AddRectFilledMultiColor(sa, sb, white, pure, pure, white);
    p.dl->AddRectFilledMultiColor(sa, sb, 0, 0, pack({0.0f, 0.0f, 0.0f, 1.0f}, p.alpha), pack({0.0f, 0.0f, 0.0f, 1.0f}, p.alpha));
    outline(p, {sa.x - t, sa.y - t}, {sb.x + t, sb.y + t}, th.outline);
    const Hit square = hit(p, "sv", sa, sb);
    if (square.held) {
        sat = std::clamp((ImGui::GetIO().MousePos.x - sa.x) / (sb.x - sa.x), 0.0f, 1.0f);
        val = 1.0f - std::clamp((ImGui::GetIO().MousePos.y - sa.y) / (sb.y - sa.y), 0.0f, 1.0f);
    }
    const ImVec2 cursor(sa.x + sat * (sb.x - sa.x), sa.y + (1.0f - val) * (sb.y - sa.y));
    outline(p, {cursor.x - 3 * t, cursor.y - 3 * t}, {cursor.x + 4 * t, cursor.y + 4 * t}, {0.0f, 0.0f, 0.0f, 1.0f});
    outline(p, {cursor.x - 2 * t, cursor.y - 2 * t}, {cursor.x + 3 * t, cursor.y + 3 * t}, {1.0f, 1.0f, 1.0f, 1.0f});

    const ImVec2 ha(sb.x + snap(f, 5.0f), sa.y);
    const ImVec2 hb(ha.x + snap(f, 8.0f), sb.y);
    for (int i = 0; i < 6; ++i) {
        float r0, g0, b0, r1, g1, b1;
        ImGui::ColorConvertHSVtoRGB(float(i) / 6.0f, 1.0f, 1.0f, r0, g0, b0);
        ImGui::ColorConvertHSVtoRGB(float(i + 1) / 6.0f, 1.0f, 1.0f, r1, g1, b1);
        const float y0 = ha.y + (hb.y - ha.y) * float(i) / 6.0f;
        const float y1 = ha.y + (hb.y - ha.y) * float(i + 1) / 6.0f;
        fillV(p, {ha.x, y0}, {hb.x, y1}, {r0, g0, b0, 1.0f}, {r1, g1, b1, 1.0f});
    }
    outline(p, {ha.x - t, ha.y - t}, {hb.x + t, hb.y + t}, th.outline);
    const Hit hueBar = hit(p, "hue", ha, hb);
    if (hueBar.held)
        hue = std::clamp((ImGui::GetIO().MousePos.y - ha.y) / (hb.y - ha.y), 0.0f, 0.999f);
    const float hy = std::floor(ha.y + hue * (hb.y - ha.y));
    fill(p, {ha.x - 2 * t, hy}, {hb.x + 2 * t, hy + t}, {1.0f, 1.0f, 1.0f, 1.0f});

    const ImVec2 aa(hb.x + snap(f, 4.0f), sa.y);
    const ImVec2 ab(aa.x + snap(f, 8.0f), sb.y);
    drawSwatch(p, aa, ab, {value.r, value.g, value.b, 0.0f});
    p.dl->AddRectFilledMultiColor(aa, ab, pack({value.r, value.g, value.b, 1.0f}, p.alpha), pack({value.r, value.g, value.b, 1.0f}, p.alpha), pack({value.r, value.g, value.b, 0.0f}, p.alpha), pack({value.r, value.g, value.b, 0.0f}, p.alpha));
    outline(p, {aa.x - t, aa.y - t}, {ab.x + t, ab.y + t}, th.outline);
    const Hit alphaBar = hit(p, "alpha", aa, ab);
    float alpha = value.a;
    if (alphaBar.held)
        alpha = 1.0f - std::clamp((ImGui::GetIO().MousePos.y - aa.y) / (ab.y - aa.y), 0.0f, 1.0f);
    const float ay = std::floor(aa.y + (1.0f - alpha) * (ab.y - aa.y));
    fill(p, {aa.x - 2 * t, ay}, {ab.x + 2 * t, ay + t}, {1.0f, 1.0f, 1.0f, 1.0f});

    std::snprintf(buffer, sizeof buffer, "%d,%d,%d,%d", int(value.r * 255.0f + 0.5f), int(value.g * 255.0f + 0.5f), int(value.b * 255.0f + 0.5f), int(value.a * 255.0f + 0.5f));
    const ImVec2 ta(origin.x, sb.y + snap(f, 6.0f));
    drawWell(p, ta, {ta.x + snap(f, 162.0f), ta.y + snap(f, 16.0f)});
    text(p, regularFont(f), {ta.x + snap(f, 6.0f), ta.y + t}, th.text, buffer);

    if (square.held || hueBar.held || alphaBar.held) {
        storage->SetFloat(hueKey, hue);
        Color next;
        ImGui::ColorConvertHSVtoRGB(hue, sat, val, next.r, next.g, next.b);
        next.a = alpha;
        state.assign(next);
    }
    endPopup();
}

float swatchButton(const Frame& f, int index, float right, float y, State<Color>& state) {
    const ImVec2 a(right + snap(f, 1.0f) - snap(f, swatchWidth), y + snap(f, 3.0f));
    const ImVec2 b(right + snap(f, 1.0f), a.y + snap(f, swatchHeight));
    ImGui::PushID(index);
    const Hit h = hit(f, "swatch", a, b);
    Color shown = state.value;
    if (!f.enabled)
        shown = mix(shown, theme(f).panelBottom, 0.45f);
    drawSwatch(f, a, b, shown);
    if (h.hovered)
        outline(f, a, b, {1.0f, 1.0f, 1.0f, 0.35f});
    if (h.clicked)
        ImGui::OpenPopup("picker");
    colorPopup(f, "picker", {a.x - snap(f, 160.0f), b.y + snap(f, 3.0f)}, state);
    ImGui::PopID();
    return a.x - snap(f, 3.0f);
}

float keyButton(const Frame& f, int index, float right, float y, const std::shared_ptr<BindEntry>& entry) {
    const Theme& th = theme(f);
    const Color accent = accentOf(f);
    Registry& registry = *f.lib->registry;
    const bool listening = registry.listening.lock() == entry;
    const std::string label = listening ? std::string("[...]") : keyLabel(entry->binding->value.key);
    const float width = measure(regularFont(f), label.c_str()).x - snap(f, 1.0f);
    const ImVec2 a(right + snap(f, 1.0f) - width, y);
    const ImVec2 b(right + snap(f, 1.0f), y + snap(f, rowHeight));
    ImGui::PushID(index);
    const Hit h = hit(f, "key", {a.x - snap(f, 2.0f), a.y}, b);
    text(f, regularFont(f), {a.x, y + snap(f, 1.0f)}, !f.enabled ? th.textDisabled : listening || h.hovered ? mix(accent, th.text, 0.2f) : th.textDim, label);
    if (h.clicked)
        registry.listening = listening ? std::weak_ptr<BindEntry>() : std::weak_ptr<BindEntry>(entry);
    if (h.rightClicked)
        ImGui::OpenPopup("mode");
    const char* modes[] = {"hold", "toggle", "always on"};
    const ImVec2 size(snap(f, 78.0f), snap(f, listRowHeight) * 3.0f + snap(f, 6.0f));
    PopupScope popup = beginPopup(f, "mode", {b.x - size.x, b.y}, size);
    if (popup.open) {
        float ry = b.y + snap(f, 3.0f);
        for (int i = 0; i < 3; ++i) {
            ImGui::PushID(i);
            const ImVec2 ra(b.x - size.x + snap(f, 2.0f), ry);
            const ImVec2 rb(b.x - snap(f, 2.0f), ry + snap(f, listRowHeight));
            const Hit row = hit(popup.frame, "row", ra, rb);
            if (row.hovered)
                fill(popup.frame, ra, rb, {1.0f, 1.0f, 1.0f, 0.045f});
            const bool current = int(entry->binding->value.mode) == i;
            text(popup.frame, regularFont(f), {ra.x + snap(f, 6.0f), ry}, current ? mix(accent, th.text, 0.15f) : row.hovered ? th.text : th.textDim, modes[i]);
            if (row.clicked) {
                Binding next = entry->binding->value;
                next.mode = static_cast<BindMode>(i);
                entry->binding->assign(next);
                ImGui::CloseCurrentPopup();
            }
            ImGui::PopID();
            ry += snap(f, listRowHeight);
        }
        endPopup();
    }
    ImGui::PopID();
    return a.x - snap(f, 9.0f);
}

struct StepperPart {
    std::shared_ptr<State<int>> state;
    int low = 0;
    int high = 10;
    int step = 1;
};

float stepperButtons(const Frame& f, float right, float y, const StepperPart& part) {
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    const float cy = y + snap(f, 7.0f);
    const ImVec2 plusA(right - snap(f, 9.0f), y);
    const ImVec2 minusA(right - snap(f, 50.0f), y);
    const Hit plus = hit(f, "plus", plusA, {right, y + snap(f, rowHeight)});
    const Hit minus = hit(f, "minus", minusA, {minusA.x + snap(f, 12.0f), y + snap(f, rowHeight)});
    if (plus.clicked)
        part.state->assign(std::min(part.state->value + part.step, part.high));
    if (minus.clicked)
        part.state->assign(std::max(part.state->value - part.step, part.low));
    const Color pc = !f.enabled ? th.textDisabled : plus.hovered ? th.text : th.textDim;
    const Color mc = !f.enabled ? th.textDisabled : minus.hovered ? th.text : th.textDim;
    fill(f, {right - snap(f, 6.0f), cy}, {right - t, cy + t}, pc);
    fill(f, {right - snap(f, 4.0f), cy - snap(f, 2.0f)}, {right - snap(f, 3.0f), cy + snap(f, 3.0f)}, pc);
    fill(f, {minusA.x + snap(f, 3.0f), cy}, {minusA.x + snap(f, 8.0f), cy + t}, mc);
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%d", part.state->value);
    textCentred(f, regularFont(f), right - snap(f, 48.0f), right, y + t, f.enabled ? th.textDim : th.textDisabled, buffer);
    return minusA.x - snap(f, 4.0f);
}

struct ToggleNode : Node {
    std::shared_ptr<State<bool>> state;
    std::shared_ptr<GroupData> children;
    std::shared_ptr<GroupData> options;
    std::unique_ptr<Group> childrenGroup;
    std::unique_ptr<Group> optionsGroup;
    std::vector<std::shared_ptr<BindEntry>> keys;
    std::vector<std::shared_ptr<State<Color>>> colors;
    std::vector<StepperPart> steppers;
    std::shared_ptr<Registry> registry;
    std::string path;
    std::string tooltip;
    bool checkable = true;
    bool collapsed = false;
    float optionsHeight = 0.0f;
    float childHeight = 0.0f;

    bool expanded() const {
        return children && !children->nodes.empty() && (checkable ? state->value && !collapsed : state->value);
    }

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const Color accent = accentOf(f);
        const float t = snap(f, 1.0f);
        const float row = snap(f, rowHeight);
        float right = pos.x + width;
        const bool hasChildren = children && !children->nodes.empty();

        if (hasChildren) {
            const bool turned = approach(f, ImGui::GetID("open"), expanded() ? 1.0f : 0.0f, 0.0f) > 0.5f;
            const ImVec2 size = iconSize(f, turned ? Icon::ChevronDown : Icon::ChevronRight);
            const ImVec2 a(right - snap(f, 15.0f), pos.y);
            const Hit h = checkable ? hit(f, "chevron", a, {right, pos.y + row}) : Hit{};
            if (h.clicked && state->value)
                collapsed = !collapsed;
            drawIcon(f, turned ? Icon::ChevronDown : Icon::ChevronRight, {std::floor(right - snap(f, 8.0f) - size.x * 0.5f), pos.y + snap(f, turned ? 6.0f : 3.0f)}, !f.enabled ? th.textDisabled : h.hovered ? th.text : th.textDim);
            right -= snap(f, 18.0f);
        }
        for (std::size_t i = 0; i < steppers.size(); ++i) {
            ImGui::PushID(int(100 + i));
            right = stepperButtons(f, right, pos.y, steppers[i]);
            ImGui::PopID();
        }
        for (std::size_t i = keys.size(); i-- > 0;)
            right = keyButton(f, int(200 + i), right, pos.y, keys[i]);
        for (std::size_t i = colors.size(); i-- > 0;)
            right = swatchButton(f, int(300 + i), right, pos.y, *colors[i]);
        if (options && !options->nodes.empty()) {
            const ImVec2 size = iconSize(f, Icon::Gear);
            const ImVec2 a(right - size.x - t, pos.y + snap(f, 2.0f));
            const Hit h = hit(f, "gear", {a.x - 2 * t, pos.y}, {right, pos.y + row});
            drawIcon(f, Icon::Gear, a, !f.enabled ? th.textDisabled : h.hovered || ImGui::IsPopupOpen("options") ? th.text : mix(th.textDim, th.text, 0.1f));
            if (h.clicked)
                ImGui::OpenPopup("options");
            const ImVec2 popupSize(snap(f, 190.0f), optionsHeight + snap(f, 16.0f));
            PopupScope popup = beginPopup(f, "options", {right - popupSize.x, pos.y + row + t}, popupSize, true);
            if (popup.open) {
                Frame inner = popup.frame;
                if (optionsHeight <= 0.0f)
                    inner.alpha = 0.0f;
                optionsHeight = drawGroup(inner, *options, {right - popupSize.x + snap(f, 8.0f), pos.y + row + t + snap(f, 8.0f)}, popupSize.x - snap(f, 16.0f));
                endPopup();
            }
            right = a.x - snap(f, 4.0f);
        }

        const float labelX = pos.x + (checkable ? snap(f, 18.0f) : 0.0f);
        const float labelWidth = measure(regularFont(f), state->label.c_str()).x;
        const float reach = checkable ? std::min(labelX + labelWidth + snap(f, 4.0f), right) : pos.x + width;
        const Hit h = hit(f, "toggle", pos, {std::max(reach, pos.x + t), pos.y + row});
        if (h.clicked) {
            state->assign(!state->value);
            if (state->value)
                collapsed = false;
        }
        const float hover = animate(f, ImGui::GetID("hover"), h.hovered ? 1.0f : 0.0f, 0.08f);
        if (checkable) {
            const float on = animate(f, ImGui::GetID("on"), state->value ? 1.0f : 0.0f, 0.09f);
            const ImVec2 a(pos.x, pos.y + snap(f, 3.0f));
            const ImVec2 b(a.x + snap(f, checkSize), a.y + snap(f, checkSize));
            fill(f, {a.x - t, a.y - t}, {b.x + t, b.y + t}, th.outline);
            fill(f, a, b, mix(th.frameLine, shade(th.frameLine, 1.5f), hover));
            fill(f, {a.x + t, a.y + t}, {b.x - t, b.y - t}, th.well);
            if (on > 0.0f) {
                Frame lit = f;
                lit.alpha = f.alpha * on * (f.enabled ? 1.0f : 0.4f);
                const Color top = mix(accent, {1.0f, 1.0f, 1.0f, 1.0f}, 0.06f + 0.1f * hover);
                fill(lit, {a.x - t, a.y - t}, {b.x + t, b.y + t}, tone(accent, 0.18f, 0.0f, 0.0f));
                fill(lit, a, b, mix(shade(accent, 0.7f), grey(140.0f), 0.15f));
                fillV(lit, {a.x + t, a.y + t}, {b.x - t, b.y - t}, top, tone(accent, 0.72f, 0.7f, 0.64f));
            }
        }
        const Color labelColor = !f.enabled ? th.textDisabled : f.depth > 0 ? th.textDim : th.text;
        text(f, regularFont(f), {labelX, pos.y + t}, labelColor, state->label);
        if (!tooltip.empty()) {
            const ImVec2 a(labelX + labelWidth + snap(f, 8.0f), pos.y + snap(f, 3.0f));
            drawIcon(f, Icon::Info, a, th.textDisabled);
            if (f.lib->tooltips && (h.hovered || ImGui::IsMouseHoveringRect({a.x - 3 * t, pos.y}, {a.x + snap(f, 8.0f), pos.y + row})))
                f.lib->tooltip = tooltip;
        }

        float height = row;
        const float open = hasChildren ? approach(f, ImGui::GetID("open"), expanded() ? 1.0f : 0.0f, 14.5f) : 0.0f;
        if (open > 0.0f) {
            const float indent = snap(f, 12.0f);
            Frame inner = f;
            inner.depth = f.depth + 1;
            if (checkable && !state->value)
                inner.alpha *= 0.29f;
            const float shownBody = childHeight > 0.0f ? std::floor(childHeight * open + 0.5f) : 100000.0f;
            ImGui::PushClipRect({pos.x - snap(f, 4.0f), pos.y + row}, {pos.x + width + snap(f, 4.0f), pos.y + row + shownBody}, true);
            const float body = drawGroup(inner, *children, {pos.x + indent, pos.y + row}, width - indent);
            childHeight = body;
            const float lineX = pos.x + snap(f, 4.0f);
            const float lineTop = pos.y + snap(f, 14.0f);
            const float lineBottom = pos.y + row + body - snap(f, 7.0f);
            fill(inner, {lineX, lineTop}, {lineX + t, lineBottom}, th.frameLine);
            fill(inner, {lineX - t, lineBottom - t}, {lineX + 2 * t, lineBottom + 2 * t}, shade(th.frameLine, 1.5f));
            ImGui::PopClipRect();
            height += std::floor(body * open + 0.5f);
        }
        return height;
    }
};

struct ColorNode : Node {
    std::shared_ptr<State<Color>> state;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        text(f, regularFont(f), {pos.x, pos.y + snap(f, 1.0f)}, !f.enabled ? th.textDisabled : f.depth > 0 ? th.textDim : th.text, state->label);
        swatchButton(f, 0, pos.x + width, pos.y, *state);
        return snap(f, rowHeight);
    }
};

struct KeybindNode : Node {
    std::shared_ptr<BindEntry> entry;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        text(f, regularFont(f), {pos.x, pos.y + snap(f, 1.0f)}, !f.enabled ? th.textDisabled : f.depth > 0 ? th.textDim : th.text, flags->label);
        keyButton(f, 0, pos.x + width, pos.y, entry);
        return snap(f, rowHeight);
    }
};

struct StepperNode : Node {
    StepperPart part;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        text(f, regularFont(f), {pos.x, pos.y + snap(f, 1.0f)}, !f.enabled ? th.textDisabled : f.depth > 0 ? th.textDim : th.text, flags->label);
        stepperButtons(f, pos.x + width, pos.y, part);
        return snap(f, rowHeight);
    }
};

int resizeText(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        std::string* target = static_cast<std::string*>(data->UserData);
        target->resize(std::size_t(data->BufTextLen));
        data->Buf = target->data();
    }
    return 0;
}

bool inputBox(const Frame& f, const char* id, ImVec2 a, ImVec2 b, std::string& buffer, const std::string& placeholder, Icon icon, bool password) {
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    const bool over = f.interactive && f.enabled && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(a, b);
    drawField(f, a, b, animate(f, ImGui::GetID(id), over ? 1.0f : 0.0f, 0.15f), false);
    float left = a.x + snap(f, 7.0f);
    if (icon != Icon::None) {
        const ImVec2 size = iconSize(f, icon);
        drawIcon(f, icon, {a.x + snap(f, 7.0f), a.y + snap(f, 3.0f)}, th.textDisabled);
        left = a.x + snap(f, 14.0f) + size.x;
    }
    bool changed = false;
    if (f.interactive) {
        ImGui::PushFont(regularFont(f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {0.0f, t});
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, f.alpha);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(th.text.r, th.text.g, th.text.b, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_TextDisabled, ImVec4(th.textDisabled.r, th.textDisabled.g, th.textDisabled.b, 1.0f));
        const Color accent = accentOf(f);
        ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, ImVec4(accent.r, accent.g, accent.b, 0.4f));
        ImGui::SetCursorScreenPos({left, a.y});
        ImGui::SetNextItemWidth(b.x - left - snap(f, 4.0f));
        ImGuiInputTextFlags inputFlags = ImGuiInputTextFlags_CallbackResize;
        if (password)
            inputFlags |= ImGuiInputTextFlags_Password;
        if (!f.enabled)
            inputFlags |= ImGuiInputTextFlags_ReadOnly;
        buffer.reserve(64);
        changed = ImGui::InputTextWithHint(id, placeholder.c_str(), buffer.data(), buffer.capacity() + 1, inputFlags, resizeText, &buffer);
        if (ImGui::IsItemActive())
            outline(f, a, b, shade(accent, 0.75f));
        ImGui::PopStyleColor(4);
        ImGui::PopStyleVar(3);
        ImGui::PopFont();
    }
    return changed;
}

struct TextInputNode : Node {
    std::shared_ptr<State<std::string>> state;
    std::string buffer;
    std::string synced;
    std::string placeholder;
    Icon icon = Icon::None;
    bool password = false;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const float room = state->label.empty() ? 0.0f : snap(f, 12.0f);
        if (synced != state->value) {
            buffer = state->value;
            synced = state->value;
        }
        Frame g = f;
        if (!f.enabled)
            g.alpha *= 0.45f;
        const ImVec2 a(pos.x - snap(f, 1.0f), pos.y + room + snap(f, 2.0f));
        const ImVec2 b(pos.x + width + snap(f, 1.0f), a.y + snap(f, 16.0f));
        if (inputBox(g, "##input", a, b, buffer, placeholder, icon, password)) {
            synced = buffer;
            state->assign(buffer);
        }
        if (!state->label.empty())
            text(g, regularFont(f), {pos.x, pos.y + snap(f, 1.0f)}, th.textDim, state->label);
        return room + snap(f, 21.0f);
    }
};

struct InputRowNode : Node {
    std::shared_ptr<State<std::string>> state;
    std::string buffer;
    std::string synced;
    std::string placeholder;
    std::vector<ButtonConfig> buttons;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const float t = snap(f, 1.0f);
        const float gap = snap(f, 7.0f);
        const float each = snap(f, 46.0f);
        const float row = (each + gap) * float(buttons.size());
        if (synced != state->value) {
            buffer = state->value;
            synced = state->value;
        }
        const ImVec2 a(pos.x - t, pos.y + snap(f, 2.0f));
        const ImVec2 b(pos.x + width + t - row, a.y + snap(f, 16.0f));
        if (inputBox(f, "##row", a, b, buffer, placeholder, Icon::None, false)) {
            synced = buffer;
            state->assign(buffer);
        }
        float x = b.x + gap;
        for (std::size_t i = 0; i < buttons.size(); ++i) {
            const ImVec2 ba(x, a.y);
            const ImVec2 bb(i + 1 == buttons.size() ? pos.x + width + t : x + each, b.y);
            ImGui::PushID(int(i));
            const Hit h = hit(f, "button", ba, bb);
            const float hover = animate(f, ImGui::GetID("hover"), h.held ? -0.4f : h.hovered ? 1.0f : 0.0f, 0.08f);
            ImGui::PopID();
            drawButton(f, ba, bb, std::max(hover, 0.0f), !f.enabled);
            textCentred(f, regularFont(f), ba.x, bb.x, ba.y + t, f.enabled ? th.buttonText : th.textDisabled, fit(regularFont(f), buttons[i].label, bb.x - ba.x - snap(f, 6.0f)));
            if (h.clicked && buttons[i].onClick)
                buttons[i].onClick();
            x = bb.x + gap;
        }
        return snap(f, 19.0f);
    }
};

struct ListNode : Node {
    std::shared_ptr<State<int>> state;
    std::vector<ListItem> items;
    std::string filter;
    std::string placeholder;
    std::string summary;
    int visibleRows = 8;
    float rowSize = listRowHeight;
    bool searchable = false;
    bool framed = true;
    float scroll = 0.0f;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const Color accent = accentOf(f);
        const float t = snap(f, 1.0f);
        const float rowH = snap(f, rowSize);
        const float textDrop = std::floor((rowH - snap(f, listRowHeight)) * 0.5f);
        const bool bled = !framed && f.bleedRight > f.bleedLeft;
        float y = pos.y + snap(f, framed ? 2.0f : -3.0f);
        if (searchable) {
            inputBox(f, "##filter", {pos.x - t, y}, {pos.x + width + t, y + snap(f, 16.0f)}, filter, placeholder, Icon::Search, false);
            y += snap(f, 21.0f);
        }
        std::vector<int> shown;
        for (int i = 0; i < int(items.size()); ++i) {
            std::string hay = items[i].text;
            std::string needle = filter;
            std::transform(hay.begin(), hay.end(), hay.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            std::transform(needle.begin(), needle.end(), needle.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            if (needle.empty() || hay.find(needle) != std::string::npos)
                shown.push_back(i);
        }
        const float natural = y + rowH * float(visibleRows) + 2 * t;
        const ImVec2 a(bled ? f.bleedLeft - t : pos.x - t, y);
        const ImVec2 b(bled ? f.bleedRight + t : pos.x + width + t, bled ? std::max(natural, f.bleedBottom + t) : natural);
        if (framed)
            drawListFrame(f, a, b);
        const float content = rowH * float(shown.size());
        const float view = b.y - a.y - 2 * t;
        const float limit = std::max(content - view, 0.0f);
        const float wheel = ImGui::GetIO().MouseWheel;
        if (f.interactive && f.enabled && wheel != 0.0f && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(a, b) && ((wheel > 0.0f && scroll > 0.0f) || (wheel < 0.0f && scroll < limit))) {
            scroll -= wheel * rowH * 2.0f * theme(f).scrollSpeed;
            ImGui::GetIO().MouseWheel = 0.0f;
        }
        scroll = std::clamp(scroll, 0.0f, limit);
        const float offset = std::floor(approach(f, ImGui::GetID("scroll"), scroll, 22.0f));
        ImGui::PushClipRect({a.x + t, a.y + t}, {b.x - t, b.y - t}, true);
        const int filled = framed ? int(shown.size()) : std::max(int(shown.size()), int(std::ceil((view + offset) / rowH)));
        for (int n = 0; n < filled; ++n) {
            const float ry = a.y + t + float(n) * rowH - offset;
            if (ry + rowH < a.y || ry > b.y)
                continue;
            const ImVec2 ra(a.x + t, ry);
            const ImVec2 rb(b.x - t - (limit > 0.0f ? snap(f, 5.0f) : 0.0f), ry + rowH);
            if (!framed)
                fill(f, ra, rb, grey(n % 2 == 0 ? 10.0f + 0.75f * float(theme(f).rowContrast) : 10.0f));
            if (n >= int(shown.size()))
                continue;
            const int index = shown[n];
            ImGui::PushID(index);
            const Hit row = hit(f, "row", ra, rb);
            const bool selected = state->value == index;
            const float hover = animate(f, ImGui::GetID("hover"), row.hovered && !selected ? 1.0f : 0.0f, 0.15f);
            if (selected) {
                fill(f, ra, rb, grey(34.0f));
                fill(f, ra, {ra.x + 2 * t, rb.y}, accent);
            } else if (hover > 0.0f) {
                fill(f, ra, rb, {1.0f, 1.0f, 1.0f, (framed ? 0.04f : 0.05f) * hover});
            }
            float textX = ra.x + snap(f, 9.0f);
            if (items[index].image != ImTextureID{}) {
                const float edge = snap(f, 12.0f);
                const float top = std::floor(ry + (rowH - edge) * 0.5f);
                fill(f, {textX - t, top - t}, {textX + edge + t, top + edge + t}, th.outline);
                f.dl->AddImage(items[index].image, {textX, top}, {textX + edge, top + edge}, {0.0f, 0.0f}, {1.0f, 1.0f}, pack({1.0f, 1.0f, 1.0f, 1.0f}, f.alpha));
                textX += edge + snap(f, 9.0f);
            }
            const Color c = !f.enabled ? th.textDisabled : selected ? mix(th.text, accent, 0.45f) : mix(th.buttonText, th.text, 0.6f * hover);
            text(f, regularFont(f), {textX, ry + textDrop}, c, items[index].text);
            if (!items[index].tag.empty())
                textRight(f, boldFont(f), rb.x - snap(f, 9.0f), ry + textDrop - t, selected ? th.textDim : th.textDisabled, items[index].tag);
            if (row.clicked)
                state->assign(index);
            ImGui::PopID();
        }
        ImGui::PopClipRect();
        if (limit > 0.0f) {
            const float track = view - 4 * t;
            const float thumb = std::max(std::floor(track * view / content), snap(f, 12.0f));
            const float top = a.y + 3 * t + std::floor((track - thumb) * (offset / limit));
            fill(f, {b.x - snap(f, 4.0f), top}, {b.x - snap(f, 2.0f), top + thumb}, grey(84.0f));
            if (offset < limit - 1.0f && framed)
                fillV(f, {a.x + t, b.y - snap(f, 15.0f)}, {b.x - snap(f, 6.0f), b.y - t}, {th.well.r, th.well.g, th.well.b, 0.0f}, {th.well.r, th.well.g, th.well.b, 0.75f});
        }
        if (!framed)
            return natural - 2 * t - pos.y;
        float height = b.y - pos.y + snap(f, 3.0f);
        if (!summary.empty()) {
            char buffer[128];
            std::snprintf(buffer, sizeof buffer, summary.c_str(), int(shown.size()), int(items.size()));
            text(f, regularFont(f), {pos.x, b.y + snap(f, 4.0f)}, th.textDim, buffer);
            height += snap(f, 15.0f);
        }
        return height;
    }
};

void drawSection(Frame& f, SectionData& section, ImVec2 pos, float width) {
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    Frame local = f;
    if (section.height < 0.0f)
        local.alpha = 0.0f;
    const bool card = f.window && f.window->card();
    if (!section.framed) {
        const float inset = snap(f, card ? 1.0f : 2.0f);
        section.height = drawGroup(local, *section.body, {pos.x + inset, pos.y}, width - 2 * inset);
        return;
    }
    const bool paned = !section.panes.empty();
    float top = pos.y + (paned ? snap(f, paneTabHeight) : 0.0f);
    const float height = std::max(section.height, 0.0f) + section.stretch - (top - pos.y);
    const ImVec2 a(pos.x, top);
    const ImVec2 b(pos.x + width, top + height);
    outline(local, a, b, th.frameLine);
    outline(local, {a.x + t, a.y + t}, {b.x - t, b.y - t}, th.outline);
    fillV(local, {a.x + 2 * t, a.y + 2 * t}, {b.x - 2 * t, b.y - 2 * t}, th.panelGradient ? mix(th.panelBottom, th.panelTop, th.gradientDepth) : th.panelBottom, th.panelBottom);

    GroupData* body = section.body.get();
    const float padding = theme(f).sectionPadding;
    float contentTop = top + snap(f, card ? 9.0f : padding + 3.0f);
    local.bleedLeft = a.x + 2 * t;
    local.bleedRight = b.x - 2 * t;
    local.bleedBottom = b.y - 2 * t;
    if (paned) {
        section.pane->value = std::clamp(section.pane->value, 0, int(section.panes.size()) - 1);
        float x = pos.x;
        for (int i = 0; i < int(section.panes.size()); ++i) {
            const bool active = section.pane->value == i;
            const std::string& label = section.paneLabels[i];
            const float inner = measure(regularFont(f), label.c_str()).x + snap(f, 16.0f);
            const float left = x + (i == 0 ? 2 * t : t);
            const float right = left + inner;
            ImGui::PushID(&section);
            ImGui::PushID(i);
            const Hit h = hit(local, "pane", {x, pos.y}, {right + 2 * t, top});
            const float hover = animate(f, ImGui::GetID("hover"), h.hovered && !active ? 1.0f : 0.0f, 0.1f);
            ImGui::PopID();
            ImGui::PopID();
            if (h.clicked)
                section.pane->assign(i);
            if (active) {
                fill(local, {x, pos.y}, {right + 2 * t, pos.y + t}, th.frameLine);
                fill(local, {x, pos.y + t}, {x + t, top}, th.frameLine);
                fill(local, {left - t, pos.y + t}, {right + t, top + t}, th.outline);
                fill(local, {right + t, pos.y + t}, {right + 2 * t, top}, th.frameLine);
                fillV(local, {left, pos.y + 2 * t}, {right, top + 2 * t}, th.panelTop, th.panelTop);
                accentLine(local, {left, pos.y + 2 * t}, inner, true);
            } else {
                fill(local, {left - t, pos.y + t}, {right + t, top}, th.outline);
                fill(local, {left - t, pos.y + 2 * t}, {right + 2 * t, pos.y + 3 * t}, th.frameLine);
                fillV(local, {left, pos.y + 4 * t}, {right, top}, mix(grey(22.0f), grey(30.0f), hover), mix(grey(15.0f), grey(22.0f), hover));
                fill(local, {right + t, pos.y + 3 * t}, {right + 2 * t, top}, th.frameLine);
            }
            textCentred(local, boldFont(f), left, right, pos.y + (active ? t : 2 * t), active ? th.text : mix(th.textDisabled, th.textDim, hover), label);
            x = right + 2 * t;
        }
        body = section.panes[section.pane->value].get();
        contentTop = top + snap(f, 6.0f);
    } else {
        const float titleWidth = section.title.empty() ? 0.0f : measure(boldFont(f), section.title.c_str()).x;
        const float lineStart = section.title.empty() ? a.x + 2 * t : a.x + snap(f, 12.0f) + titleWidth;
        if (!section.title.empty()) {
            fill(local, {a.x + snap(f, 4.0f), a.y}, {lineStart, a.y + 2 * t}, mix(th.panelTop, th.page, 0.5f));
            fill(local, {a.x + t, a.y + t}, {a.x + snap(f, 4.0f), a.y + 2 * t}, shade(th.text, 0.95f));
            text(local, boldFont(f), {a.x + snap(f, 9.0f), a.y - snap(f, 8.0f)}, th.text, section.title);
        }
        accentLine(local, {lineStart, a.y + t}, b.x - t - lineStart, true);
    }
    ImGui::PushID(&section);
    const float side = snap(f, padding + 1.0f);
    const float bodyHeight = drawGroup(local, *body, {pos.x + side, contentTop}, width - 2 * side);
    ImGui::PopID();
    section.height = contentTop - pos.y + bodyHeight + snap(f, card ? 3.0f : padding - 1.0f);
}

ImVec2 dragHandle(const Frame& f, const SectionData& section, ImVec2 pos, float width, ImVec2& end) {
    const float t = snap(f, 1.0f);
    if (!section.framed || section.fullWidth)
        return end = pos;
    if (!section.panes.empty()) {
        float x = pos.x;
        for (std::size_t i = 0; i < section.paneLabels.size(); ++i)
            x += measure(regularFont(f), section.paneLabels[i].c_str()).x + snap(f, 16.0f) + (i == 0 ? 4 * t : 3 * t);
        end = {pos.x + width, pos.y + snap(f, paneTabHeight)};
        return {x, pos.y};
    }
    const float titleWidth = section.title.empty() ? snap(f, 40.0f) : measure(boldFont(f), section.title.c_str()).x;
    end = {pos.x + snap(f, 12.0f) + titleWidth, pos.y + snap(f, 6.0f)};
    return {pos.x, pos.y - snap(f, 8.0f)};
}

float layoutSections(Frame& f, PageData& page, ImVec2 pos, float width, int columns, const std::vector<float>& weights) {
    const bool card = f.window && f.window->card();
    const bool movable = f.window && !f.window->card() && !f.window->panel && f.interactive && f.alpha > 0.5f;
    const bool moving = f.lib->config.theme.animations && (!f.window || f.window->config.animated);
    const float gap = snap(f, theme(f).sectionGap);
    const float between = card ? snap(f, 5.0f) : gap;
    const float rise = snap(f, sectionTitleRoom);
    const float t = snap(f, 1.0f);
    columns = std::max(columns, 1);
    const float usable = width - between * float(columns - 1);
    float weightSum = 0.0f;
    for (int i = 0; i < columns; ++i)
        weightSum += i < int(weights.size()) ? std::max(weights[std::size_t(i)], 0.01f) : 1.0f;
    std::vector<float> starts(std::size_t(columns), pos.x);
    std::vector<float> widths(std::size_t(columns), 0.0f);
    float cursor = pos.x;
    for (int i = 0; i < columns; ++i) {
        const float weight = i < int(weights.size()) ? std::max(weights[std::size_t(i)], 0.01f) : 1.0f;
        starts[std::size_t(i)] = cursor;
        widths[std::size_t(i)] = i == columns - 1 ? pos.x + width - cursor : std::floor(usable * weight / weightSum + 0.5f);
        cursor += widths[std::size_t(i)] + between;
    }

    const int total = int(page.data.size());
    std::vector<int> order;
    std::vector<char> taken(std::size_t(total), 0);
    for (const int index : page.order)
        if (index >= 0 && index < total && !taken[std::size_t(index)]) {
            taken[std::size_t(index)] = 1;
            order.push_back(index);
        }
    for (int i = 0; i < total; ++i)
        if (!taken[std::size_t(i)])
            order.push_back(i);
    page.order = order;
    if (page.drag >= total || (page.drag >= 0 && !movable))
        page.drag = -1;

    const ImVec2 mouse = ImGui::GetIO().MousePos;
    SectionData* dragged = page.drag >= 0 ? page.data[std::size_t(page.drag)].get() : nullptr;
    int dropColumn = 0;
    int dropBefore = -1;
    if (dragged) {
        dropColumn = columns - 1;
        for (int c = 0; c < columns; ++c)
            if (mouse.x < starts[std::size_t(c)] + widths[std::size_t(c)] + between * 0.5f) {
                dropColumn = c;
                break;
            }
        for (const int index : order) {
            const SectionData& other = *page.data[std::size_t(index)];
            if (&other == dragged || !other.visible || other.fullWidth || other.placed != dropColumn)
                continue;
            if (mouse.y - page.grab.y + snap(f, 10.0f) < other.shown.y + std::max(other.height, 0.0f) * 0.5f) {
                dropBefore = index;
                break;
            }
        }
    }
    std::vector<int> sequence;
    for (const int index : order) {
        if (dragged && index == page.drag)
            continue;
        if (dragged && index == dropBefore)
            sequence.push_back(page.drag);
        sequence.push_back(index);
    }
    if (dragged && dropBefore < 0)
        sequence.push_back(page.drag);

    struct Slot {
        SectionData* section;
        int index;
        ImVec2 at;
        float width;
    };
    std::vector<Slot> slots;
    std::vector<float> heights(std::size_t(columns), 0.0f);
    std::vector<float> natural(std::size_t(columns), 0.0f);
    std::vector<SectionData*> last(std::size_t(columns), nullptr);
    const auto level = [&] {
        const float tallest = *std::max_element(natural.begin(), natural.end());
        for (std::size_t i = 0; i < last.size(); ++i) {
            if (last[i])
                last[i]->stretch = card ? tallest - natural[i] : 0.0f;
            last[i] = nullptr;
            natural[i] = 0.0f;
        }
    };
    float base = pos.y;
    for (const int index : sequence) {
        SectionData* section = page.data[std::size_t(index)].get();
        if (!section->visible)
            continue;
        const float used = std::max(section->height, 0.0f);
        const float extra = card ? snap(f, 3.0f) : 0.0f;
        const float lead = !section->framed ? 0.0f : section->panes.empty() ? rise + extra : rise - t + extra;
        if (section->fullWidth) {
            const float tallest = *std::max_element(heights.begin(), heights.end());
            const float y = base + (section->framed || tallest <= 0.0f ? tallest : tallest - gap + snap(f, card ? 2.0f : 4.0f));
            level();
            section->stretch = 0.0f;
            section->placed = -1;
            slots.push_back({section, index, {pos.x, y + lead}, width});
            base = y + lead + used + gap;
            std::fill(heights.begin(), heights.end(), 0.0f);
            continue;
        }
        int column = section == dragged ? dropColumn : section->slot >= 0 ? std::min(section->slot, columns - 1) : section->column;
        if (column < 0 || column >= columns)
            column = int(std::min_element(heights.begin(), heights.end()) - heights.begin());
        const std::size_t c = std::size_t(column);
        if (last[c])
            last[c]->stretch = 0.0f;
        section->placed = column;
        slots.push_back({section, index, {starts[c], base + heights[c] + lead}, widths[c]});
        heights[c] += lead + used + section->stretch + gap;
        natural[c] += lead + used + gap;
        last[c] = section;
    }
    const float extent = base + *std::max_element(heights.begin(), heights.end()) - gap - pos.y;
    level();
    page.extent = {width, extent};

    const float k = 1.0f - std::exp(-16.0f * f.lib->dt * std::max(theme(f).animationSpeed, 0.01f));
    std::vector<int> rank(slots.size(), 0);
    if (f.reveal >= 0.0f)
        for (std::size_t i = 0; i < slots.size(); ++i)
            for (std::size_t j = 0; j < slots.size(); ++j)
                if (slots[j].at.y < slots[i].at.y || (slots[j].at.y == slots[i].at.y && slots[j].at.x < slots[i].at.x))
                    ++rank[i];
    for (std::size_t n = 0; n < slots.size(); ++n) {
        const Slot& slot = slots[n];
        SectionData& section = *slot.section;
        Frame local = f;
        float lift = 0.0f;
        if (f.reveal >= 0.0f) {
            const float delay = std::min(0.085f * float(rank[n]), 0.9f);
            const float p = std::clamp((f.reveal - delay) / (1.0f - delay), 0.0f, 1.0f);
            local.alpha *= p;
            lift = std::floor(snap(f, 24.0f) * (1.0f - p) + 0.5f);
        }
        section.layout = {slot.at.x - pos.x, slot.at.y - pos.y};
        section.layoutWidth = slot.width;
        if (&section == dragged) {
            const float used = std::max(section.height, 0.0f) + section.stretch;
            const ImVec2 a = slot.at;
            const ImVec2 b(a.x + slot.width, a.y + used);
            fill(f, a, b, tone(accentOf(f), 33.0f / 224.0f, 23.0f / 110.0f, 20.0f / 61.0f));
            outline(f, a, b, tone(accentOf(f), 104.0f / 224.0f, 78.0f / 110.0f, 79.0f / 61.0f));
            continue;
        }
        if (section.seen != f.lib->frame - 1 || !moving) {
            section.shown = slot.at;
        } else {
            section.shown.x += (slot.at.x - section.shown.x) * k;
            section.shown.y += (slot.at.y - section.shown.y) * k;
            if (std::fabs(slot.at.x - section.shown.x) < 0.5f && std::fabs(slot.at.y - section.shown.y) < 0.5f)
                section.shown = slot.at;
        }
        section.seen = f.lib->frame;
        const ImVec2 at(std::floor(section.shown.x + 0.5f), std::floor(section.shown.y + 0.5f));
        if (movable && !dragged && section.framed && !section.fullWidth) {
            ImVec2 end;
            const ImVec2 start = dragHandle(f, section, {at.x, at.y + lift}, slot.width, end);
            ImGui::PushID(&section);
            const Hit h = hit(local, "move", start, end);
            ImGui::PopID();
            if (h.held && ImGui::IsMouseDragging(ImGuiMouseButton_Left, snap(f, 4.0f))) {
                page.drag = slot.index;
                page.grab = {mouse.x - at.x, mouse.y - at.y};
            }
        }
        drawSection(local, section, {at.x, at.y + lift}, slot.width);
    }
    if (dragged) {
        const ImVec2 at(std::floor(mouse.x - page.grab.x), std::floor(mouse.y - page.grab.y));
        dragged->shown = at;
        dragged->seen = f.lib->frame;
        drawSection(f, *dragged, at, widths[std::size_t(dropColumn)]);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            page.order = sequence;
            for (const Slot& slot : slots)
                slot.section->slot = slot.section->placed;
            page.drag = -1;
        }
    }
    return extent;
}

PageData* shownPage(WindowData& w) {
    if (w.data.empty())
        return nullptr;
    w.shownTab = std::clamp(w.shownTab, 0, int(w.data.size()) - 1);
    TabData& tab = *w.data[std::size_t(w.shownTab)];
    if (tab.data.empty())
        return nullptr;
    w.shownPage = std::clamp(w.shownPage, 0, int(tab.data.size()) - 1);
    return tab.data[std::size_t(w.shownPage)].get();
}

void drawWindow(LibraryData& lib, WindowData& w) {
    ImGuiIO& io = ImGui::GetIO();
    const float scale = lib.config.scale;
    Frame f;
    f.lib = &lib;
    f.window = &w;
    f.scale = scale;

    const bool moving = w.config.animated && lib.config.theme.animations;
    const float target = w.config.visible ? 1.0f : 0.0f;
    if (!moving)
        w.visibility = target;
    else if (w.visibility < target)
        w.visibility = std::min(w.visibility + lib.dt * std::max(lib.config.theme.animationSpeed, 0.01f) / 0.175f, target);
    else
        w.visibility = std::max(w.visibility - lib.dt * std::max(lib.config.theme.animationSpeed, 0.01f) / 0.175f, target);
    if (w.visibility <= 0.0f)
        return;
    f.alpha = w.visibility * w.visibility * (3.0f - 2.0f * w.visibility) * w.config.opacity;
    f.interactive = w.config.visible;

    const float t = snap(f, 1.0f);
    const bool tabbed = !w.panel && !w.card() && !w.data.empty();
    const float band = w.panel && w.config.title.empty() ? 4.0f : tabbed ? titleBand : titleBand - 1.0f;
    const float chromeTop = snap(f, band) + (tabbed ? 4 * t + snap(f, tabHeight) : 5 * t);
    PageData* page = w.panel ? nullptr : shownPage(w);
    const bool subtabs = tabbed && page && w.data[std::size_t(w.shownTab)]->data.size() > 1;

    ImVec2 wanted(snap(f, w.size.x), snap(f, w.size.y));
    if (w.config.autoHeight || w.panel) {
        const float inner = w.bodyHeight < 0.0f ? snap(f, 40.0f) : w.bodyHeight;
        wanted.y = chromeTop + inner + snap(f, frameSide) + snap(f, w.panel ? 6.0f : tabbed ? 5.0f : 3.0f);
    }
    if (w.shownSize.x <= 0.0f)
        w.shownSize = wanted;
    const bool smooth = moving && (w.config.autoHeight || w.card());
    const float k = 1.0f - std::exp(-8.0f * lib.dt * std::max(lib.config.theme.animationSpeed, 0.01f));
    w.shownSize.x += (wanted.x - w.shownSize.x) * (smooth ? k : 1.0f);
    w.shownSize.y += (wanted.y - w.shownSize.y) * (smooth ? k : 1.0f);
    if (std::fabs(wanted.x - w.shownSize.x) < 0.25f && std::fabs(wanted.y - w.shownSize.y) < 0.25f)
        w.shownSize = wanted;
    w.settled = std::fabs(wanted.x - w.shownSize.x) < 1.0f && std::fabs(wanted.y - w.shownSize.y) < 1.0f;
    const ImVec2 size(std::floor(w.shownSize.x + 0.5f), std::floor(w.shownSize.y + 0.5f));
    const bool centred = !w.panel && w.config.autoHeight && w.config.position.x < 0.0f;
    if (!w.placed) {
        w.position = centred ? ImVec2(std::floor(io.DisplaySize.x * 0.5f), std::floor(io.DisplaySize.y * 0.5f)) : w.config.position.x < 0.0f ? ImVec2(std::floor((io.DisplaySize.x - size.x) * 0.5f), std::floor((io.DisplaySize.y - size.y) * 0.5f)) : ImVec2(w.config.position.x, w.config.position.y);
        w.placed = true;
    }
    ImVec2 origin = w.position;
    if (centred)
        origin = {std::floor(w.position.x - size.x * 0.5f), std::floor(w.position.y - size.y * 0.5f)};
    if (!w.panel)
        origin.y += std::floor(snap(f, 10.0f) * (1.0f - w.visibility) + 0.5f);

    char name[48];
    std::snprintf(name, sizeof name, "##ui%p", static_cast<void*>(&w));
    ImGui::SetNextWindowPos(origin);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {1.0f, 1.0f});
    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNav;
    if (!w.config.visible)
        windowFlags |= ImGuiWindowFlags_NoInputs;
    const bool began = ImGui::Begin(name, nullptr, windowFlags);
    ImGui::PopStyleVar(4);
    if (!began) {
        ImGui::End();
        return;
    }
    f.dl = ImGui::GetWindowDrawList();
    const Theme& th = theme(f);
    const ImVec2 a = origin;
    const ImVec2 b(origin.x + size.x, origin.y + size.y);
    const float side = snap(f, frameSide);

    drawFrame(f, a, b, band, !tabbed);
    const ImVec2 ia(a.x + side, a.y + snap(f, band) + (tabbed ? 4 : 5) * t);
    const ImVec2 ib(b.x - side, b.y - side);
    fill(f, ia, ib, w.panel ? th.well : th.page);

    if (band > 4.0f)
        waveTitle(f, {a.x + snap(f, 9.0f), a.y + snap(f, 3.0f)}, w.config.title, w.config.titleWave && th.titleWave && th.shimmer, 2.5f);
    if (w.config.controls) {
        const ImVec2 close(b.x - snap(f, 16.0f), a.y + snap(f, 7.0f));
        const ImVec2 minimise(b.x - snap(f, 32.0f), close.y);
        const Hit hc = hit(f, "close", {close.x - 3 * t, close.y - 3 * t}, {close.x + snap(f, 11.0f), close.y + snap(f, 11.0f)});
        const Hit hm = hit(f, "minimise", {minimise.x - 3 * t, close.y - 3 * t}, {minimise.x + snap(f, 11.0f), close.y + snap(f, 11.0f)});
        const Color idle = shade(th.frameEdge, 0.95f);
        const Color cc = mix(idle, th.text, animate(f, ImGui::GetID("closeHover"), hc.hovered ? 1.0f : 0.0f, 0.15f));
        const Color mc = mix(idle, th.text, animate(f, ImGui::GetID("minimiseHover"), hm.hovered ? 1.0f : 0.0f, 0.15f));
        fill(f, {minimise.x + t, close.y + 4 * t}, {minimise.x + 9 * t, close.y + 5 * t}, th.outline);
        fill(f, {minimise.x, close.y + 3 * t}, {minimise.x + 8 * t, close.y + 4 * t}, mc);
        for (int pass = 0; pass < 3; ++pass)
            for (int row = 0; row < 8; ++row) {
                const int inset = row < 4 ? row : 7 - row;
                for (const int column : {inset, 7 - inset}) {
                    const ImVec2 p(close.x + float(column) * t, close.y + float(row) * t);
                    if (pass == 0)
                        fill(f, {p.x + t, p.y + t}, {p.x + 2 * t, p.y + 2 * t}, th.outline);
                    else if (pass == 1)
                        fill(f, {p.x - t, p.y}, {p.x + 2 * t, p.y + t}, {cc.r, cc.g, cc.b, 0.31f});
                    else
                        fill(f, p, {p.x + t, p.y + t}, cc);
                }
            }
        if (hc.clicked || hm.clicked) {
            w.config.visible = false;
            if (hc.clicked && w.closed)
                w.closed();
        }
    }
    if (w.config.draggable) {
        const Hit drag = hit(f, "drag", a, {b.x - (w.config.controls ? snap(f, 44.0f) : 0.0f), a.y + snap(f, band) + 3 * t});
        if (drag.held && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f)) {
            if (!w.dragging) {
                w.dragging = true;
                w.dragRaw = w.position;
            }
            w.dragRaw.x += io.MouseDelta.x;
            w.dragRaw.y += io.MouseDelta.y;
            ImVec2 next = w.dragRaw;
            const float reach = snap(f, w.config.snap);
            if (reach > 0.0f) {
                if (std::fabs(next.x) < reach)
                    next.x = 0.0f;
                if (std::fabs(next.y) < reach)
                    next.y = 0.0f;
                if (std::fabs(io.DisplaySize.x - (next.x + size.x)) < reach)
                    next.x = io.DisplaySize.x - size.x;
                if (std::fabs(io.DisplaySize.y - (next.y + size.y)) < reach)
                    next.y = io.DisplaySize.y - size.y;
            }
            w.position = {std::floor(next.x), std::floor(next.y)};
        } else if (!drag.held) {
            w.dragging = false;
        }
    }
    if (w.config.topmost)
        ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());

    if (w.panel) {
        Frame body = f;
        if (w.bodyHeight < 0.0f)
            body.alpha = 0.0f;
        ImGui::PushID("body");
        w.bodyHeight = drawGroup(body, *w.panelBody, {ia.x + snap(f, 4.0f), ia.y + snap(f, 4.0f)}, ib.x - ia.x - snap(f, 8.0f));
        ImGui::PopID();
        ImGui::End();
        return;
    }

    float top = ia.y;
    if (tabbed) {
        const int count = int(w.data.size());
        w.selected->value = std::clamp(w.selected->value, 0, count - 1);
        const float cell = std::floor((ib.x - ia.x + 2 * t) / float(count));
        fill(f, {ia.x - t, top}, {ib.x + t, top + t}, th.frameLine);
        fill(f, {ia.x, top + t}, {ib.x, top + 2 * t}, shade(th.frameFill, 0.9f));
        fill(f, {ia.x, top + 2 * t}, {ib.x, top + snap(f, tabHeight) - 2 * t}, shade(th.page, 0.86f));
        fill(f, {ia.x - t, top + snap(f, tabHeight) - 2 * t}, {ib.x + t, top + snap(f, tabHeight) - t}, th.frameLine);
        fill(f, {ia.x, top + snap(f, tabHeight) - t}, {ib.x, top + snap(f, tabHeight)}, th.outline);
        for (int i = 0; i < count; ++i) {
            const float x0 = ia.x - t + cell * float(i);
            const float x1 = i == count - 1 ? ib.x + t : x0 + cell;
            const bool active = w.selected->value == i;
            ImGui::PushID(i);
            const Hit h = hit(f, "tab", {x0 + t, top}, {x1, top + snap(f, tabHeight)});
            const float hover = animate(f, ImGui::GetID("hover"), h.hovered && !active ? 1.0f : 0.0f, 0.12f);
            ImGui::PopID();
            if (h.clicked)
                w.selected->assign(i);
            if (i < count - 1)
                fill(f, {x1 - t, top + t}, {x1, top + snap(f, tabHeight) - 2 * t}, th.frameLine);
            if (active) {
                fill(f, {std::max(x0 - 2 * t, ia.x - 2 * t), top - 3 * t}, {std::min(x1 + t, ib.x + 2 * t), top}, th.outline);
                fill(f, {std::max(x0 - t, ia.x - 2 * t), top - 2 * t}, {std::min(x1, ib.x + 2 * t), top}, th.frameLine);
                fill(f, {std::max(x0, ia.x - t), top - t}, {x1 - t, top}, th.outline);
                if (i == count - 1) {
                    fill(f, {ib.x + t, top - 2 * t}, {ib.x + 2 * t, top}, th.frameLine);
                    fill(f, {ib.x, top - t}, {ib.x + t, top}, th.outline);
                }
                fill(f, {std::max(x0, ia.x - t), top}, {i == count - 1 ? x1 : x1 - t, top + snap(f, tabHeight)}, th.outline);
                fill(f, {std::max(x0 + t, ia.x), top}, {x1 - 2 * t, top + snap(f, tabHeight)}, th.page);
                accentLine(f, {std::max(x0 + t, ia.x), top}, x1 - 2 * t - std::max(x0 + t, ia.x), true);
            } else if (hover > 0.0f) {
                fill(f, {x0 + t, top + 2 * t}, {x1 - t, top + snap(f, tabHeight) - 2 * t}, {1.0f, 1.0f, 1.0f, 0.025f * hover});
            }
            ImFont* font = boldFont(f);
            const std::string& label = w.data[std::size_t(i)]->label;
            textCentred(f, font, x0, x1 - t, top + snap(f, active ? 3.0f : 4.0f), active ? th.text : mix(th.textDim, th.text, 0.04f + 0.25f * hover), label);
        }
        top += snap(f, tabHeight);
    }

    if (w.shownTab != w.selected->value && !w.fadingOut && !w.panel && !w.data.empty())
        w.fadingOut = true;
    if (tabbed) {
        TabData& tab = *w.data[std::size_t(std::clamp(w.shownTab, 0, int(w.data.size()) - 1))];
        if (w.shownTab == w.selected->value && w.shownPage != tab.selected->value && !w.fadingOut)
            w.fadingOut = true;
    }
    if (w.fadingOut) {
        w.fade -= lib.dt * th.animationSpeed / (w.card() ? 0.2f : 0.1f);
        if (w.fade <= 0.0f || !moving) {
            w.fade = moving ? -0.6f : 1.0f;
            w.fadingOut = false;
            w.shownTab = w.selected->value;
            if (!w.data.empty())
                w.shownPage = w.data[std::size_t(std::clamp(w.shownTab, 0, int(w.data.size()) - 1))]->selected->value;
            page = shownPage(w);
        }
    } else if (w.fade < 1.0f) {
        if (w.card() && w.fade < 0.0f && !w.settled && moving)
            w.fade = -0.6f;
        else
            w.fade = moving ? std::min(w.fade + lib.dt * th.animationSpeed / (w.card() ? 0.25f : 0.167f), 1.0f) : 1.0f;
    }

    if (subtabs) {
        TabData& tab = *w.data[std::size_t(w.shownTab)];
        const int count = int(tab.data.size());
        const float left = ia.x + snap(f, pageMargin);
        const float cell = (ib.x - ia.x - 2 * snap(f, pageMargin)) / float(count);
        for (int i = 0; i < count; ++i) {
            const PageData& sub = *tab.data[std::size_t(i)];
            const bool active = tab.selected->value == i;
            ImFont* font = active ? boldFont(f) : regularFont(f);
            const ImVec2 glyph = iconSize(f, sub.icon);
            const float labelWidth = measure(font, sub.label.c_str()).x;
            const float group = labelWidth + (sub.icon != Icon::None ? glyph.x + snap(f, 5.0f) : 0.0f);
            const float cellLeft = std::floor(left + cell * float(i));
            const float cellRight = std::floor(left + cell * float(i + 1));
            const float x = cellLeft + std::floor((cellRight - cellLeft - group) * 0.5f);
            ImGui::PushID(1000 + i);
            const Hit h = hit(f, "subtab", {cellLeft, top}, {cellRight, top + snap(f, subtabHeight)});
            const float hover = animate(f, ImGui::GetID("hover"), h.hovered ? 1.0f : 0.0f, 0.1f);
            ImGui::PopID();
            if (h.clicked)
                tab.selected->assign(i);
            const Color c = active ? th.text : mix(th.textDim, th.text, 0.5f * hover);
            const float ty = top + snap(f, active ? 4.0f : 5.0f);
            if (sub.icon != Icon::None) {
                const assets::IconBitmap* bitmap = findIcon(sub.icon);
                drawIcon(f, sub.icon, {x, top + snap(f, 4.0f + float(bitmap ? bitmap->top : 0))}, c);
            }
            plainText(f, font, {x + group - labelWidth, ty}, c, sub.label.c_str());
        }
        top += snap(f, subtabHeight);
    }

    const ImVec2 va(ia.x, top);
    const ImVec2 vb(ib.x, ib.y - (tabbed ? snap(f, 9.0f) : t));
    if (page) {
        Frame body = f;
        if (moving && !w.card() && !w.fadingOut && w.fade >= 0.0f && w.fade < 1.0f)
            body.reveal = w.fade;
        else
            body.alpha = f.alpha * std::clamp(w.fade, 0.0f, 1.0f);
        const float margin = snap(f, pageMargin);
        const float view = vb.y - va.y;
        const bool footer = tabbed && !w.config.footerTitle.empty();
        const float limit = std::max(page->contentHeight + (footer ? snap(f, 27.0f) : margin) - view, 0.0f);
        page->scrollTarget = std::clamp(page->scrollTarget, 0.0f, limit);
        page->scroll += (page->scrollTarget - page->scroll) * (1.0f - std::exp(-18.0f * lib.dt));
        if (std::fabs(page->scrollTarget - page->scroll) < 0.5f)
            page->scroll = page->scrollTarget;
        const float offset = std::floor(page->scroll);
        if (th.grid && tabbed) {
            const float pitch = snap(f, 5.0f);
            const float gridTop = va.y - (subtabs ? snap(f, subtabHeight) : 0.0f);
            for (float gx = va.x + t; gx < vb.x; gx += pitch)
                fill(f, {gx, gridTop}, {gx + t, vb.y}, {1.0f, 1.0f, 1.0f, 0.008f * th.gridStrength});
        }
        ImGui::PushClipRect({va.x, va.y - (tabbed ? snap(f, 4.0f) : 0.0f)}, vb, true);
        const float inset = tabbed ? margin : snap(f, 3.0f);
        ImGui::PushID(page);
        const float lead = tabbed ? -snap(f, 2.0f) : 0.0f;
        const float used = layoutSections(body, *page, {va.x + inset, va.y + lead - offset}, vb.x - va.x - 2 * inset, w.config.columns, w.config.columnWeights);
        ImGui::PopID();
        page->contentHeight = used + lead;
        ImGui::PopClipRect();
        if (!w.config.autoHeight && f.interactive && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(va, vb) && io.MouseWheel != 0.0f)
            page->scrollTarget -= io.MouseWheel * snap(f, 45.0f) * th.scrollSpeed;
        if (w.config.autoHeight)
            w.bodyHeight = used;
        if (limit > 0.0f && !w.config.autoHeight) {
            const float fadeSize = snap(f, std::max(th.edgeFade, 0.0f));
            const Color clear = {th.page.r, th.page.g, th.page.b, 0.0f};
            const Color veil = {th.page.r, th.page.g, th.page.b, 0.7f};
            if (offset > 0.0f)
                fillV(f, va, {vb.x, va.y + fadeSize}, veil, clear);
            if (offset < limit - 1.0f)
                fillV(f, {va.x, vb.y - fadeSize}, vb, clear, veil);
            const float thumb = std::max(std::floor(view * view / (view + limit)), snap(f, 16.0f));
            const float y = va.y + std::floor((view - thumb) * (offset / limit));
            const float moved = std::fabs(y - page->thumbTop) + std::fabs(thumb - page->thumbSize);
            page->thumbTop = y;
            page->thumbSize = thumb;
            page->trail = moved > 0.0f ? 1.0f : std::max(page->trail - lib.dt / 2.5f, 0.0f);
            const float dim = std::clamp(page->trail * 5.0f, 0.0f, 1.0f);
            if (dim > 0.0f)
                fill(f, {vb.x - snap(f, 3.0f), va.y}, {vb.x - t, vb.y}, {0.031f, 0.031f, 0.031f, dim});
            fill(f, {vb.x - snap(f, 4.0f), y}, {vb.x - snap(f, 3.0f), y + thumb}, {1.0f, 1.0f, 1.0f, 0.065f});
            fill(f, {vb.x - snap(f, 3.0f), y}, {vb.x - t, y + thumb}, grey(85.0f));
        }
    }

    if (!w.config.footerTitle.empty() && tabbed) {
        const float nameWidth = measure(boldFont(f), w.config.footerTitle.c_str()).x;
        const float detailWidth = measure(regularFont(f), w.config.footerText.c_str()).x;
        const bool picture = w.config.footerImage != ImTextureID{};
        const float textX = snap(f, picture ? 36.0f : 8.0f);
        const ImVec2 ca(ia.x + 2 * t, ib.y - snap(f, 36.0f));
        const ImVec2 cb(ca.x + textX + std::max(nameWidth, detailWidth) + snap(f, 5.0f), ib.y - 2 * t);
        outline(f, ca, cb, th.frameLine);
        fill(f, {ca.x + t, ca.y + t}, {cb.x - t, cb.y - t}, th.outline);
        fillV(f, {ca.x + 2 * t, ca.y + 2 * t}, {cb.x - 2 * t, cb.y - 2 * t}, th.panelTop, th.panelBottom);
        if (picture)
            f.dl->AddImage(w.config.footerImage, {ca.x + snap(f, 4.0f), ca.y + snap(f, 4.0f)}, {ca.x + snap(f, 30.0f), ca.y + snap(f, 30.0f)}, {0.0f, 0.0f}, {1.0f, 1.0f}, pack({1.0f, 1.0f, 1.0f, 1.0f}, f.alpha));
        waveTitle(f, {ca.x + textX + t, ca.y + snap(f, 2.0f)}, w.config.footerTitle, th.shimmer, 0.0f);
        text(f, regularFont(f), {ca.x + textX + t, ca.y + snap(f, 17.0f)}, th.textDim, w.config.footerText);
    }

    if (w.config.resizable && !w.config.autoHeight) {
        const ImVec2 ga(b.x - snap(f, 12.0f), b.y - snap(f, 12.0f));
        const Hit grip = hit(f, "grip", ga, b);
        if (grip.hovered || grip.held)
            fill(f, {b.x - snap(f, 12.0f), b.y - snap(f, 12.0f)}, {b.x - snap(f, 9.0f), b.y - snap(f, 9.0f)}, accentOf(f));
        if (grip.held) {
            w.size.x = std::clamp(w.size.x + io.MouseDelta.x / scale, w.config.minSize.x, w.config.maxSize.x);
            w.size.y = std::clamp(w.size.y + io.MouseDelta.y / scale, w.config.minSize.y, w.config.maxSize.y);
            w.shownSize = {snap(f, w.size.x), snap(f, w.size.y)};
        }
    }
    ImGui::End();
}

ImVec2 cornerOrigin(Corner corner, ImVec2 size, ImVec2 display, float margin) {
    const bool right = corner == Corner::TopRight || corner == Corner::BottomRight;
    const bool centre = corner == Corner::TopCenter || corner == Corner::BottomCenter;
    const bool bottom = corner == Corner::BottomLeft || corner == Corner::BottomCenter || corner == Corner::BottomRight;
    const float x = centre ? std::floor((display.x - size.x) * 0.5f) : right ? display.x - size.x - margin : margin;
    return {x, bottom ? display.y - size.y - margin : margin};
}

Hit overlayHit(const char* id, ImVec2 a, ImVec2 b) {
    Hit result;
    ImGui::SetNextWindowPos(a);
    ImGui::SetNextWindowSize({b.x - a.x, b.y - a.y});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {1.0f, 1.0f});
    if (ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing)) {
        ImGui::SetCursorScreenPos(a);
        result.clicked = ImGui::InvisibleButton("hit", {b.x - a.x, b.y - a.y});
        result.hovered = ImGui::IsItemHovered();
        result.held = ImGui::IsItemActive();
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    return result;
}

void drawWatermark(LibraryData& lib) {
    WatermarkConfig& mark = lib.watermark;
    if (!lib.hasWatermark || !mark.visible || mark.opacity <= 0.0f)
        return;
    Frame f;
    f.lib = &lib;
    f.scale = lib.config.scale;
    f.dl = ImGui::GetForegroundDrawList();
    f.alpha = std::clamp(mark.opacity, 0.0f, 1.0f);
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float nameStart = snap(f, 34.0f);
    float ink = nameStart + measure(boldFont(f), mark.title.c_str()).x - 2 * t;
    for (const std::string& field : mark.fields)
        ink += snap(f, 9.0f) + measure(regularFont(f), "/").x - 2 * t + snap(f, 8.0f) + measure(regularFont(f), field.c_str()).x - 2 * t;
    const ImVec2 size(ink + snap(f, 14.0f), snap(f, 40.0f));
    ImVec2 a = mark.position.x < 0.0f ? cornerOrigin(mark.corner, size, display, snap(f, 12.0f)) : ImVec2(mark.position.x, mark.position.y);
    a = {std::floor(std::clamp(a.x, 0.0f, std::max(display.x - size.x, 0.0f))), std::floor(std::clamp(a.y, 0.0f, std::max(display.y - size.y, 0.0f)))};
    if (mark.draggable) {
        const Hit h = overlayHit("##blossomWatermark", a, {a.x + size.x, a.y + size.y});
        if (h.held && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f)) {
            a.x = std::floor(a.x + ImGui::GetIO().MouseDelta.x);
            a.y = std::floor(a.y + ImGui::GetIO().MouseDelta.y);
            mark.position = {a.x, a.y};
        }
    }
    const ImVec2 b(a.x + size.x, a.y + size.y);
    outline(f, a, b, th.frameEdge);
    outline(f, {a.x + t, a.y + t}, {b.x - t, b.y - t}, th.outline);
    outline(f, {a.x + 2 * t, a.y + 2 * t}, {b.x - 2 * t, b.y - 2 * t}, th.frameLine);
    fill(f, {a.x + 3 * t, a.y + 3 * t}, {b.x - 3 * t, b.y - 3 * t}, th.frameFill);
    outline(f, {a.x + 7 * t, a.y + 7 * t}, {b.x - 7 * t, b.y - 7 * t}, th.frameLine);
    outline(f, {a.x + 8 * t, a.y + 8 * t}, {b.x - 8 * t, b.y - 8 * t}, th.outline);
    fill(f, {a.x + 9 * t, a.y + 9 * t}, {b.x - 9 * t, b.y - 9 * t}, grey(15.0f));
    drawIcon(f, mark.icon, {a.x + snap(f, 12.0f), a.y + snap(f, 12.0f)}, mix(th.accent, {1.0f, 1.0f, 1.0f, 1.0f}, 0.55f), th.accent);
    float x = a.x + nameStart;
    plainText(f, boldFont(f), {x, a.y + snap(f, 12.0f)}, th.text, mark.title.c_str());
    x += measure(boldFont(f), mark.title.c_str()).x - 2 * t;
    for (const std::string& field : mark.fields) {
        x += snap(f, 9.0f);
        text(f, regularFont(f), {x, a.y + snap(f, 13.0f)}, th.textDim, "/");
        x += measure(regularFont(f), "/").x - 2 * t + snap(f, 8.0f);
        text(f, regularFont(f), {x, a.y + snap(f, 13.0f)}, th.textDim, field);
        x += measure(regularFont(f), field.c_str()).x - 2 * t;
    }
}

struct ToastLayout {
    ImVec2 box;
    ImVec2 boxSize;
    bool top = false;
    int horizontal = 2;
};

ToastLayout toastLayout(const Frame& f, const LibraryData& lib, ImVec2 display) {
    ToastLayout layout;
    const float t = snap(f, 1.0f);
    layout.boxSize = {measure(regularFont(f), "notifications (centre bottom)").x + snap(f, 20.0f) - 2 * t, snap(f, 20.0f)};
    if (lib.noteAnchor.x < 0.0f) {
        const Corner corner = lib.config.notificationCorner;
        layout.top = corner == Corner::TopLeft || corner == Corner::TopCenter || corner == Corner::TopRight;
        layout.horizontal = corner == Corner::TopLeft || corner == Corner::BottomLeft ? 0 : corner == Corner::TopCenter || corner == Corner::BottomCenter ? 1 : 2;
        const float margin = snap(f, 12.0f);
        const float x = layout.horizontal == 0 ? margin : layout.horizontal == 1 ? std::floor((display.x - layout.boxSize.x) * 0.5f) : display.x - margin - layout.boxSize.x;
        layout.box = {x, layout.top ? margin - snap(f, 23.0f) : display.y - margin + snap(f, 4.0f)};
        return layout;
    }
    layout.box = {std::floor(std::clamp(lib.noteAnchor.x, 0.0f, std::max(display.x - layout.boxSize.x, 0.0f))), std::floor(std::clamp(lib.noteAnchor.y, 0.0f, std::max(display.y - layout.boxSize.y, 0.0f)))};
    const float centreX = layout.box.x + layout.boxSize.x * 0.5f;
    layout.horizontal = centreX < display.x / 3.0f ? 0 : centreX > display.x * 2.0f / 3.0f ? 2 : 1;
    layout.top = layout.box.y + layout.boxSize.y * 0.5f < display.y * 0.5f;
    return layout;
}

void drawToasts(LibraryData& lib) {
    Frame f;
    f.lib = &lib;
    f.scale = lib.config.scale;
    f.dl = ImGui::GetForegroundDrawList();
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ToastLayout layout = toastLayout(f, lib, display);
    if (lib.noteHandle) {
        if (lib.noteAnchor.x < 0.0f && layout.box.y + layout.boxSize.y > display.y) {
            layout.box.y = display.y - snap(f, 12.0f) - layout.boxSize.y;
            layout.top = false;
        }
        if (layout.box.y < 0.0f)
            layout.box.y = snap(f, 12.0f);
        const ImVec2 a = layout.box;
        const ImVec2 b(a.x + layout.boxSize.x, a.y + layout.boxSize.y);
        const Hit h = overlayHit("##blossomToastHandle", a, b);
        if (h.held && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0.0f)) {
            lib.noteAnchor = {a.x + ImGui::GetIO().MouseDelta.x, a.y + ImGui::GetIO().MouseDelta.y};
            layout = toastLayout(f, lib, display);
        }
        const ImVec2 c = layout.box;
        const ImVec2 d(c.x + layout.boxSize.x, c.y + layout.boxSize.y);
        fill(f, c, d, th.outline);
        fill(f, {c.x + t, c.y + t}, {d.x - t, d.y - t}, h.hovered || h.held ? shade(th.frameLine, 1.6f) : grey(36.0f));
        fill(f, {c.x + 2 * t, c.y + 2 * t}, {d.x - 2 * t, c.y + 3 * t}, grey(31.0f));
        fillV(f, {c.x + 2 * t, c.y + 3 * t}, {d.x - 2 * t, d.y - 2 * t}, grey(24.0f), grey(19.0f));
        const char* horizontal = layout.horizontal == 0 ? "left" : layout.horizontal == 1 ? "centre" : "right";
        const std::string label = std::string("notifications (") + horizontal + (layout.top ? " top)" : " bottom)");
        textCentred(f, regularFont(f), c.x, d.x, c.y + snap(f, 3.0f), th.textDim, label);
    }
    const float gap = snap(f, 3.0f);
    float cursor = 0.0f;
    for (Toast& toast : lib.toasts) {
        toast.age += lib.dt;
        const bool leaving = toast.age > toast.note.duration;
        const float speed = th.animations ? std::max(th.animationSpeed, 0.01f) : 1000.0f;
        toast.shown = std::clamp(toast.shown + lib.dt * speed / (leaving ? -0.15f : 0.15f), 0.0f, 1.0f);
        const bool titled = !toast.note.title.empty();
        const std::vector<std::string> lines = wrap(regularFont(f), toast.note.text, snap(f, 250.0f));
        float ink = titled ? snap(f, 22.0f) + measure(boldFont(f), toast.note.title.c_str()).x - 2 * t : 0.0f;
        for (const std::string& line : lines)
            ink = std::max(ink, snap(f, 23.0f) + measure(regularFont(f), line.c_str()).x - 2 * t);
        const ImVec2 size(ink + snap(f, 9.0f), titled ? snap(f, 40.0f) + snap(f, 16.0f) * float(std::max(int(lines.size()), 1) - 1) : snap(f, 24.0f));
        if (!toast.placed) {
            toast.placed = true;
            toast.y = toast.from = toast.to = cursor;
            toast.glide = 1.0f;
        }
        if (std::fabs(toast.to - cursor) > 0.5f) {
            toast.from = toast.y;
            toast.to = cursor;
            toast.glide = 0.0f;
        }
        toast.glide = std::min(toast.glide + lib.dt * speed / 0.43f, 1.0f);
        const float g = toast.glide * toast.glide * (3.0f - 2.0f * toast.glide);
        toast.y = toast.from + (toast.to - toast.from) * g;
        const float alpha = leaving ? toast.shown : 1.0f - (1.0f - toast.shown) * (1.0f - toast.shown);
        const float slide = leaving ? 0.0f : snap(f, 12.0f) * (1.0f - alpha);
        float x = layout.box.x;
        if (layout.horizontal == 1)
            x = std::floor(layout.box.x + (layout.boxSize.x - size.x) * 0.5f);
        else if (layout.horizontal == 2)
            x = layout.box.x + layout.boxSize.x - size.x;
        const float y = layout.top ? layout.box.y + snap(f, 23.0f) + toast.y - slide : layout.box.y - snap(f, 4.0f) - toast.y - size.y + slide;
        const ImVec2 a(std::floor(x), std::floor(y));
        const ImVec2 b(a.x + size.x, a.y + size.y);
        f.alpha = alpha;
        outline(f, a, b, grey(52.0f));
        fill(f, {a.x + t, a.y + 2 * t}, {a.x + 2 * t, b.y - t}, th.outline);
        fill(f, {b.x - 2 * t, a.y + 2 * t}, {b.x - t, b.y - t}, th.outline);
        fill(f, {a.x + 2 * t, b.y - 2 * t}, {b.x - 2 * t, b.y - t}, th.outline);
        accentLine(f, {a.x + t, a.y + t}, size.x - 2 * t);
        fillV(f, {a.x + 2 * t, a.y + 2 * t}, {b.x - 2 * t, b.y - 2 * t}, grey(21.0f), grey(18.0f));
        drawIcon(f, toast.note.icon, {a.x + snap(f, 8.0f), a.y + snap(f, 8.0f)}, mix(th.accent, {1.0f, 1.0f, 1.0f, 1.0f}, 0.4f), th.accent);
        float lineY = a.y + snap(f, titled ? 21.0f : 5.0f);
        if (titled)
            plainText(f, boldFont(f), {a.x + snap(f, 22.0f), a.y + snap(f, 4.0f)}, th.text, toast.note.title.c_str());
        for (const std::string& line : lines) {
            text(f, regularFont(f), {a.x + snap(f, 23.0f), lineY}, titled ? th.textDim : th.text, line);
            lineY += snap(f, 16.0f);
        }
        if (!(leaving && toast.shown <= 0.0f))
            cursor += size.y + gap;
    }
    lib.toasts.erase(std::remove_if(lib.toasts.begin(), lib.toasts.end(), [](const Toast& toast) { return toast.age > toast.note.duration && toast.shown <= 0.0f; }), lib.toasts.end());
}

void drawTooltip(LibraryData& lib) {
    const bool empty = lib.tooltip.empty() && lib.tooltipTitle.empty();
    const std::string key = empty ? std::string() : lib.tooltipTitle + '\x1f' + lib.tooltip;
    if (empty || key != lib.lastTooltip) {
        lib.lastTooltip = key;
        lib.tooltipTime = 0.0f;
    }
    if (empty)
        return;
    lib.tooltipTime += lib.dt;
    if (lib.tooltipTime < lib.config.theme.tooltipDelay) {
        lib.tooltip.clear();
        lib.tooltipTitle.clear();
        return;
    }
    Frame f;
    f.lib = &lib;
    f.scale = lib.config.scale;
    f.dl = ImGui::GetForegroundDrawList();
    f.alpha = lib.config.theme.animations ? std::clamp((lib.tooltipTime - lib.config.theme.tooltipDelay) / 0.1f, 0.0f, 1.0f) : 1.0f;
    const Theme& th = theme(f);
    const float t = snap(f, 1.0f);
    const bool titled = !lib.tooltipTitle.empty();
    const std::vector<std::string> lines = lib.tooltip.empty() ? std::vector<std::string>() : wrap(regularFont(f), lib.tooltip, snap(f, 260.0f));
    float width = titled ? measure(boldFont(f), lib.tooltipTitle.c_str()).x : 0.0f;
    for (const std::string& line : lines)
        width = std::max(width, measure(regularFont(f), line.c_str()).x);
    const float lead = titled ? snap(f, 22.0f) : snap(f, 4.0f);
    const float trail = titled ? snap(f, 8.0f) : snap(f, 5.0f);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const ImVec2 a(std::floor(mouse.x + snap(f, 15.0f)), std::floor(mouse.y + snap(f, 16.0f)));
    const ImVec2 b(a.x + width + snap(f, 14.0f), a.y + lead + float(lines.size()) * snap(f, lineHeight) + trail - (titled && lines.empty() ? snap(f, 6.0f) : 0.0f));
    fill(f, a, b, th.frameLine);
    fill(f, {a.x + t, a.y + t}, {b.x - t, b.y - t}, th.outline);
    fill(f, {a.x + 2 * t, a.y + 2 * t}, {b.x - 2 * t, b.y - 2 * t}, th.panelBottom);
    if (titled)
        text(f, boldFont(f), {a.x + snap(f, 8.0f), a.y + snap(f, 6.0f)}, th.text, lib.tooltipTitle);
    float y = a.y + lead;
    for (const std::string& line : lines) {
        text(f, regularFont(f), {a.x + snap(f, titled ? 8.0f : 7.0f), y}, th.textDim, line);
        y += snap(f, lineHeight);
    }
    lib.tooltip.clear();
    lib.tooltipTitle.clear();
}

void updateBindings(LibraryData& lib) {
    Registry& registry = *lib.registry;
    const std::shared_ptr<BindEntry> listening = registry.listening.lock();
    if (listening) {
        const ImGuiKey key = pressedKey();
        if (key != ImGuiKey_None) {
            Binding next = listening->binding->value;
            next.key = key == ImGuiKey_Escape ? ImGuiKey_None : key;
            listening->binding->assign(next);
            registry.listening.reset();
        }
    }
    const bool typing = ImGui::GetIO().WantTextInput;
    for (std::size_t i = 0; i < registry.bindings.size();) {
        const std::shared_ptr<BindEntry> entry = registry.bindings[i].lock();
        if (!entry) {
            registry.bindings.erase(registry.bindings.begin() + std::ptrdiff_t(i));
            continue;
        }
        ++i;
        const Binding& binding = entry->binding->value;
        const std::shared_ptr<State<bool>> target = entry->target.lock();
        if (binding.mode == BindMode::Always) {
            *entry->active = true;
        } else if (binding.key == ImGuiKey_None || listening || typing) {
            if (binding.mode == BindMode::Hold)
                *entry->active = false;
            continue;
        } else if (binding.mode == BindMode::Hold) {
            *entry->active = ImGui::IsKeyDown(binding.key);
        } else if (ImGui::IsKeyPressed(binding.key, false)) {
            *entry->active = target ? !target->value : !*entry->active;
        } else {
            if (target)
                *entry->active = target->value;
            continue;
        }
        if (target)
            target->assign(*entry->active);
    }
}

struct TreeEntry {
    std::string label;
    std::string path;
    std::shared_ptr<State<Color>> colour;
    std::vector<TreeEntry> children;
    bool open = false;
};

struct TreeNode : Node {
    std::vector<TreeEntry> items;
    int visibleRows = 8;
    float scroll = 0.0f;

    struct Row {
        TreeEntry* entry;
        int depth;
        bool last;
    };

    void collect(std::vector<TreeEntry>& level, int depth, std::vector<Row>& rows) {
        for (std::size_t i = 0; i < level.size(); ++i) {
            rows.push_back({&level[i], depth, i + 1 == level.size()});
            if (!level[i].colour && level[i].open)
                collect(level[i].children, depth + 1, rows);
        }
    }

    TreeEntry* find(std::vector<TreeEntry>& level, const std::string& path) {
        for (TreeEntry& entry : level) {
            if (entry.path == path)
                return &entry;
            if (TreeEntry* found = find(entry.children, path))
                return found;
        }
        return nullptr;
    }

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const float t = snap(f, 1.0f);
        const float rowH = snap(f, 14.0f);
        std::vector<Row> rows;
        collect(items, 0, rows);
        const ImVec2 a(pos.x - t, pos.y + snap(f, 2.0f));
        const ImVec2 b(pos.x + width + t, a.y + rowH * float(visibleRows) + 2 * t);
        drawListFrame(f, a, b);
        const float content = rowH * float(rows.size());
        const float view = b.y - a.y - 2 * t;
        const float limit = std::max(content - view, 0.0f);
        const float wheel = ImGui::GetIO().MouseWheel;
        if (f.interactive && f.enabled && wheel != 0.0f && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(a, b) && ((wheel > 0.0f && scroll > 0.0f) || (wheel < 0.0f && scroll < limit))) {
            scroll -= wheel * rowH * 2.0f * theme(f).scrollSpeed;
            ImGui::GetIO().MouseWheel = 0.0f;
        }
        scroll = std::clamp(scroll, 0.0f, limit);
        const float offset = std::floor(approach(f, ImGui::GetID("scroll"), scroll, 22.0f));
        ImGui::PushClipRect({a.x + t, a.y + t}, {b.x - t, b.y - t}, true);
        std::vector<float> guideTop(8, -1.0f);
        for (std::size_t n = 0; n < rows.size(); ++n) {
            const Row& row = rows[n];
            const float ry = a.y + t + float(n) * rowH - offset;
            const float indent = snap(f, 17.0f) * float(row.depth);
            if (ry + rowH >= a.y && ry <= b.y) {
                ImGui::PushID(row.entry);
                const ImVec2 ra(a.x + t, ry);
                const ImVec2 rb(b.x - t - (limit > 0.0f ? snap(f, 5.0f) : 0.0f), ry + rowH);
                const Hit h = hit(f, "row", ra, rb);
                const float hover = animate(f, ImGui::GetID("hover"), h.hovered ? 1.0f : 0.0f, 0.15f);
                if (hover > 0.0f)
                    fill(f, ra, rb, {1.0f, 1.0f, 1.0f, 0.04f * hover});
                if (row.entry->colour) {
                    drawIcon(f, Icon::Pencil, {a.x + snap(f, 23.0f) + indent - snap(f, 17.0f), ry + snap(f, 2.0f)}, th.textDisabled);
                    const float labelX = a.x + snap(f, 42.0f) + indent - snap(f, 17.0f);
                    text(f, regularFont(f), {labelX, ry + t}, mix(th.text, th.buttonText, 0.5f + 0.5f * (1.0f - hover)), row.entry->label);
                    const float sx = labelX + measure(regularFont(f), row.entry->label.c_str()).x - 2 * t + snap(f, 8.0f);
                    const ImVec2 sa(sx, ry + snap(f, 3.0f));
                    const ImVec2 sb(sx + snap(f, 20.0f), sa.y + snap(f, 10.0f));
                    const Color c = row.entry->colour->value;
                    fill(f, sa, sb, h.hovered ? grey(130.0f) : grey(90.0f));
                    fillV(f, {sa.x + t, sa.y + t}, {sb.x - t, sb.y - t}, mix(shade(c, 1.15f), {1.0f, 1.0f, 1.0f, 1.0f}, 0.02f), shade(c, 0.55f));
                    if (h.clicked)
                        ImGui::OpenPopup("picker");
                    colorPopup(f, "picker", {sa.x, sb.y + snap(f, 3.0f)}, *row.entry->colour);
                } else {
                    if (h.clicked)
                        row.entry->open = !row.entry->open;
                    drawIcon(f, row.entry->open ? Icon::FolderOpen : Icon::Folder, {a.x + snap(f, row.entry->open ? 6.0f : 7.0f) + indent, ry + snap(f, 3.0f)}, th.textDim);
                    text(f, regularFont(f), {a.x + snap(f, 25.0f) + indent, ry + t}, mix(th.buttonText, th.text, 0.6f * hover), row.entry->label);
                    const Icon chevron = row.entry->open ? Icon::ChevronDown : Icon::ChevronRight;
                    const ImVec2 size = iconSize(f, chevron);
                    drawIcon(f, chevron, {std::floor(rb.x - snap(f, 12.0f) - size.x * 0.5f), ry + snap(f, row.entry->open ? 5.0f : 2.0f)}, h.hovered ? th.text : th.textDim);
                }
                ImGui::PopID();
            }
            if (!row.entry->colour && row.entry->open && row.depth < 7)
                guideTop[std::size_t(row.depth)] = ry + rowH + t;
            if (row.depth > 0 && row.last && guideTop[std::size_t(row.depth - 1)] >= 0.0f) {
                const float lineX = a.x + snap(f, 13.0f) + snap(f, 17.0f) * float(row.depth - 1);
                const float bottom = ry + snap(f, 8.0f);
                fill(f, {lineX, guideTop[std::size_t(row.depth - 1)]}, {lineX + t, bottom}, th.frameLine);
                fill(f, {lineX - t, bottom - t}, {lineX + 2 * t, bottom + 2 * t}, shade(th.frameLine, 1.5f));
                guideTop[std::size_t(row.depth - 1)] = -1.0f;
            }
        }
        ImGui::PopClipRect();
        if (limit > 0.0f) {
            const float track = view - 4 * t;
            const float thumb = std::max(std::floor(track * view / content), snap(f, 12.0f));
            const float top = a.y + 3 * t + std::floor((track - thumb) * (offset / limit));
            fill(f, {b.x - snap(f, 4.0f), top}, {b.x - snap(f, 2.0f), top + thumb}, grey(84.0f));
            if (offset < limit - 1.0f)
                fillV(f, {a.x + t, b.y - snap(f, 15.0f)}, {b.x - snap(f, 6.0f), b.y - t}, {th.well.r, th.well.g, th.well.b, 0.0f}, {th.well.r, th.well.g, th.well.b, 0.75f});
        }
        return b.y - pos.y + snap(f, 3.0f);
    }
};

struct RosterNode : Node {
    std::vector<std::string> names;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const float t = snap(f, 1.0f);
        const float pitch = snap(f, 16.0f);
        float y = pos.y;
        for (const std::string& name : names) {
            const ImVec2 a(pos.x - t, y + t);
            const ImVec2 b(a.x + snap(f, 13.0f), a.y + snap(f, 13.0f));
            fill(f, a, b, grey(50.0f));
            fill(f, {a.x + t, a.y + t}, {b.x - t, b.y - t}, grey(11.0f));
            const std::string initial(1, char(std::toupper(static_cast<unsigned char>(name.empty() ? '?' : name.front()))));
            textCentred(f, regularFont(f), a.x + t, b.x, y + t, th.textDim, initial);
            text(f, regularFont(f), {pos.x + snap(f, 18.0f), y}, th.text, fit(regularFont(f), name, width - snap(f, 18.0f)));
            y += pitch;
        }
        return std::max(y - pos.y, pitch);
    }
};

struct KeybindRowsNode : Node {
    std::shared_ptr<Registry> registry;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        std::vector<std::pair<std::string, std::shared_ptr<BindEntry>>> rows;
        for (const std::weak_ptr<BindEntry>& weak : registry->bindings) {
            const std::shared_ptr<BindEntry> entry = weak.lock();
            const std::shared_ptr<Flags> owner = entry ? entry->owner.lock() : nullptr;
            if (owner && entry->binding->value.key != ImGuiKey_None)
                rows.emplace_back(owner->label, entry);
        }
        std::sort(rows.begin(), rows.end(), [](const auto& l, const auto& r) { return l.first < r.first; });
        float y = pos.y;
        for (const auto& row : rows) {
            const bool on = *row.second->active;
            const Color c = on ? mix(th.text, accentOf(f), 0.12f) : th.textDim;
            text(f, regularFont(f), {pos.x, y}, c, row.first);
            const std::string tag = keyLabel(row.second->binding->value.key);
            if (on)
                textRight(f, boldFont(f), pos.x + width - snap(f, 1.0f), y - snap(f, 1.0f), c, tag);
            else
                textRight(f, regularFont(f), pos.x + width, y, c, tag);
            y += snap(f, 16.0f);
        }
        return std::max(y - pos.y, snap(f, 16.0f));
    }
};

template <class T, class N>
std::shared_ptr<N> makeNode(GroupData& group, const std::string& label, bool enabled) {
    auto node = std::make_shared<N>();
    node->flags = std::make_shared<T>();
    node->flags->label = label;
    node->flags->enabled = enabled;
    group.nodes.push_back(node);
    return node;
}

template <class T, class N>
std::shared_ptr<State<T>> makeState(const std::shared_ptr<N>& node, const T& value) {
    auto state = std::static_pointer_cast<State<T>>(node->flags);
    state->value = value;
    state->initial = value;
    return state;
}

std::string joinPath(const std::string& head, const std::string& tail) {
    if (head.empty())
        return tail;
    if (tail.empty())
        return head;
    return head + "/" + tail;
}

std::string uniqueKey(Registry& registry, std::string key) {
    const int count = ++registry.keys[key];
    if (count > 1)
        key += "#" + std::to_string(count);
    return key;
}

void writeJson(std::string& out, const std::string& value) {
    out += '"';
    for (const unsigned char c : value) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buffer[8];
                std::snprintf(buffer, sizeof buffer, "\\u%04x", unsigned(c));
                out += buffer;
            } else {
                out += char(c);
            }
        }
    }
    out += '"';
}

void writeJson(std::string& out, bool value) {
    out += value ? "true" : "false";
}

void writeJson(std::string& out, int value) {
    out += std::to_string(value);
}

void writeJson(std::string& out, float value) {
    if (!std::isfinite(value))
        value = 0.0f;
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof buffer, value);
    out.append(buffer, result.ptr);
}

void writeJson(std::string& out, const Color& value) {
    out += '[';
    writeJson(out, value.r);
    out += ", ";
    writeJson(out, value.g);
    out += ", ";
    writeJson(out, value.b);
    out += ", ";
    writeJson(out, value.a);
    out += ']';
}

void writeJson(std::string& out, const std::vector<int>& value) {
    out += '[';
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (i)
            out += ", ";
        writeJson(out, value[i]);
    }
    out += ']';
}

const char* modeName(BindMode mode) {
    return mode == BindMode::Hold ? "hold" : mode == BindMode::Always ? "always" : "toggle";
}

void writeJson(std::string& out, const Binding& value) {
    out += "{\"key\": ";
    writeJson(out, std::string(value.key == ImGuiKey_None ? "None" : ImGui::GetKeyName(value.key)));
    out += ", \"mode\": ";
    writeJson(out, std::string(modeName(value.mode)));
    out += '}';
}

bool readJson(const Json& json, bool& value) {
    if (json.kind != Json::Kind::Bool)
        return false;
    value = json.boolean;
    return true;
}

bool readJson(const Json& json, int& value) {
    if (json.kind != Json::Kind::Number || !std::isfinite(json.number))
        return false;
    value = int(std::llround(std::clamp(json.number, -2147483647.0, 2147483647.0)));
    return true;
}

bool readJson(const Json& json, float& value) {
    if (json.kind != Json::Kind::Number || !std::isfinite(json.number))
        return false;
    value = float(std::clamp(json.number, -3.0e38, 3.0e38));
    return true;
}

bool readJson(const Json& json, std::string& value) {
    if (json.kind != Json::Kind::Text)
        return false;
    value = json.text;
    return true;
}

bool readJson(const Json& json, Color& value) {
    if (json.kind != Json::Kind::Array || json.items.size() < 3 || json.items.size() > 4)
        return false;
    float channels[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    for (std::size_t i = 0; i < json.items.size(); ++i) {
        if (!readJson(json.items[i], channels[i]))
            return false;
        channels[i] = std::clamp(channels[i], 0.0f, 1.0f);
    }
    value = {channels[0], channels[1], channels[2], channels[3]};
    return true;
}

bool readJson(const Json& json, std::vector<int>& value) {
    if (json.kind != Json::Kind::Array)
        return false;
    std::vector<int> result;
    for (const Json& item : json.items) {
        int number = 0;
        if (!readJson(item, number))
            return false;
        result.push_back(number);
    }
    value = std::move(result);
    return true;
}

bool readJson(const Json& json, Binding& value) {
    if (json.kind != Json::Kind::Object)
        return false;
    const Json* key = json.find("key");
    const Json* mode = json.find("mode");
    if (!key || key->kind != Json::Kind::Text)
        return false;
    Binding result;
    result.mode = value.mode;
    if (mode && mode->kind == Json::Kind::Text)
        result.mode = mode->text == "hold" ? BindMode::Hold : mode->text == "always" ? BindMode::Always : BindMode::Toggle;
    if (key->text != "None") {
        result.key = ImGuiKey_None;
        for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k)
            if (key->text == ImGui::GetKeyName(ImGuiKey(k))) {
                result.key = ImGuiKey(k);
                break;
            }
        if (result.key == ImGuiKey_None)
            return false;
    }
    value = result;
    return true;
}

struct JsonParser {
    const char* p;
    const char* end;
    int depth = 0;

    void space() {
        while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t'))
            ++p;
    }

    bool literal(const char* word) {
        const std::size_t length = std::strlen(word);
        if (std::size_t(end - p) < length || std::strncmp(p, word, length) != 0)
            return false;
        p += length;
        return true;
    }

    bool string(std::string& out) {
        if (p >= end || *p != '"')
            return false;
        ++p;
        while (p < end && *p != '"') {
            const char c = *p++;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (p >= end)
                return false;
            const char escape = *p++;
            switch (escape) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'u': {
                if (end - p < 4)
                    return false;
                unsigned code = 0;
                for (int i = 0; i < 4; ++i) {
                    const char h = *p++;
                    code <<= 4;
                    if (h >= '0' && h <= '9')
                        code |= unsigned(h - '0');
                    else if (h >= 'a' && h <= 'f')
                        code |= unsigned(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F')
                        code |= unsigned(h - 'A' + 10);
                    else
                        return false;
                }
                if (code < 0x80) {
                    out += char(code);
                } else if (code < 0x800) {
                    out += char(0xC0 | (code >> 6));
                    out += char(0x80 | (code & 0x3F));
                } else {
                    out += char(0xE0 | (code >> 12));
                    out += char(0x80 | ((code >> 6) & 0x3F));
                    out += char(0x80 | (code & 0x3F));
                }
                break;
            }
            default:
                return false;
            }
        }
        if (p >= end)
            return false;
        ++p;
        return true;
    }

    bool value(Json& out) {
        if (++depth > 64)
            return false;
        space();
        if (p >= end)
            return false;
        if (*p == '{') {
            ++p;
            out.kind = Json::Kind::Object;
            space();
            if (p < end && *p == '}') {
                ++p;
            } else {
                for (;;) {
                    space();
                    std::string key;
                    if (!string(key))
                        return false;
                    space();
                    if (p >= end || *p != ':')
                        return false;
                    ++p;
                    Json item;
                    if (!value(item))
                        return false;
                    out.fields.emplace_back(std::move(key), std::move(item));
                    space();
                    if (p < end && *p == ',') {
                        ++p;
                        continue;
                    }
                    if (p < end && *p == '}') {
                        ++p;
                        break;
                    }
                    return false;
                }
            }
        } else if (*p == '[') {
            ++p;
            out.kind = Json::Kind::Array;
            space();
            if (p < end && *p == ']') {
                ++p;
            } else {
                for (;;) {
                    Json item;
                    if (!value(item))
                        return false;
                    out.items.push_back(std::move(item));
                    space();
                    if (p < end && *p == ',') {
                        ++p;
                        continue;
                    }
                    if (p < end && *p == ']') {
                        ++p;
                        break;
                    }
                    return false;
                }
            }
        } else if (*p == '"') {
            out.kind = Json::Kind::Text;
            if (!string(out.text))
                return false;
        } else if (literal("true")) {
            out.kind = Json::Kind::Bool;
            out.boolean = true;
        } else if (literal("false")) {
            out.kind = Json::Kind::Bool;
        } else if (literal("null")) {
            out.kind = Json::Kind::Null;
        } else {
            const char* start = p;
            while (p < end && std::strchr("+-0123456789.eE", *p))
                ++p;
            if (p == start)
                return false;
            const char* first = *start == '+' ? start + 1 : start;
            const auto result = std::from_chars(first, p, out.number);
            if (result.ec != std::errc() || result.ptr != p)
                return false;
            out.kind = Json::Kind::Number;
        }
        --depth;
        return true;
    }
};

bool parseJson(const std::string& text, Json& out) {
    JsonParser parser{text.data(), text.data() + text.size()};
    if (!parser.value(out))
        return false;
    parser.space();
    return parser.p == parser.end;
}

template <class T>
void persistAt(Registry& registry, const std::string& path, const std::shared_ptr<State<T>>& state, std::function<T(const T&)> sanitize = {}) {
    Persisted entry;
    entry.key = uniqueKey(registry, path);
    const std::weak_ptr<State<T>> weak = state;
    entry.alive = [weak] {
        const auto locked = weak.lock();
        return locked && locked->persistent;
    };
    entry.write = [weak](std::string& out) {
        if (const auto locked = weak.lock())
            writeJson(out, locked->value);
    };
    entry.read = [weak, sanitize](const Json& json) {
        const auto locked = weak.lock();
        if (!locked)
            return false;
        T value = locked->value;
        if (!readJson(json, value))
            return false;
        locked->assign(sanitize ? sanitize(value) : value);
        return true;
    };
    entry.reset = [weak] {
        if (const auto locked = weak.lock())
            locked->assign(locked->initial);
    };
    registry.persisted.push_back(std::move(entry));
}

template <class T>
void persist(GroupData& group, const std::string& label, const char* fallback, const std::shared_ptr<State<T>>& state, std::function<T(const T&)> sanitize = {}) {
    persistAt(*group.registry, joinPath(group.path, label.empty() ? std::string(fallback) : label), state, std::move(sanitize));
}

std::shared_ptr<BindEntry> makeBinding(Registry& registry, Binding value, const std::shared_ptr<Flags>& owner) {
    auto entry = std::make_shared<BindEntry>();
    entry->binding = std::make_shared<State<Binding>>();
    entry->binding->value = value;
    entry->binding->initial = value;
    entry->active = std::make_shared<bool>(false);
    entry->owner = owner;
    registry.bindings.push_back(entry);
    return entry;
}

void fitGlyphs(ImFont* font, float unit, bool bold) {
    const ImFontAtlas* atlas = font->ContainerAtlas;
    const unsigned char* alpha = atlas->TexPixelsAlpha8;
    const unsigned int* colour = atlas->TexPixelsRGBA32;
    const auto covered = [&](int x, int y0, int y1) {
        for (int y = y0; y < y1; ++y)
            if (alpha ? alpha[y * atlas->TexWidth + x] != 0 : (colour[y * atlas->TexWidth + x] >> IM_COL32_A_SHIFT) != 0)
                return true;
        return false;
    };
    for (ImFontGlyph& glyph : font->Glyphs) {
        const float width = glyph.X1 - glyph.X0;
        if (glyph.Visible && width > 0.0f) {
            float lead = 0.0f;
            float trail = 0.0f;
            if (alpha || colour) {
                const int x0 = int(glyph.U0 * float(atlas->TexWidth) + 0.5f);
                const int x1 = int(glyph.U1 * float(atlas->TexWidth) + 0.5f);
                const int y0 = int(glyph.V0 * float(atlas->TexHeight) + 0.5f);
                const int y1 = int(glyph.V1 * float(atlas->TexHeight) + 0.5f);
                const float texel = x1 > x0 ? width / float(x1 - x0) : 0.0f;
                int first = x0;
                int last = x1;
                while (first < last && !covered(first, y0, y1))
                    ++first;
                while (last > first && !covered(last - 1, y0, y1))
                    --last;
                lead = float(first - x0) * texel;
                trail = float(x1 - last) * texel;
            }
            glyph.X0 = (bold ? 0.0f : unit) - lead;
            glyph.X1 = glyph.X0 + width;
            glyph.AdvanceX = width - lead - trail + unit;
        } else if (glyph.Codepoint == ' ') {
            glyph.AdvanceX = 3.0f * unit;
        }
        if (int(glyph.Codepoint) < font->IndexAdvanceX.Size)
            font->IndexAdvanceX[int(glyph.Codepoint)] = glyph.AdvanceX;
    }
}

void nudgeGlyph(ImFont* font, ImWchar codepoint, float lift, float advance, float shift = 0.0f) {
    ImFontGlyph* glyph = const_cast<ImFontGlyph*>(font->FindGlyphNoFallback(codepoint));
    if (!glyph)
        return;
    glyph->X0 += shift;
    glyph->X1 += shift;
    glyph->Y0 += lift;
    glyph->Y1 += lift;
    if (advance > 0.0f) {
        glyph->AdvanceX = advance;
        font->IndexAdvanceX[int(codepoint)] = advance;
    }
}

ImFont* loadFont(const std::string& directory, const char* file, float size) {
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    const std::string path = directory + "/" + file;
    std::FILE* probe = nullptr;
#ifdef _MSC_VER
    fopen_s(&probe, path.c_str(), "rb");
#else
    probe = std::fopen(path.c_str(), "rb");
#endif
    if (!probe)
        return nullptr;
    std::fclose(probe);
    static const ImWchar ranges[] = {0x0020, 0x00FF, 0};
    ImFontConfig config;
    config.PixelSnapH = true;
    config.OversampleH = 1;
    config.OversampleV = 1;
    config.FontBuilderFlags = freetypeMonochrome | freetypeMonoHinting;
    return atlas->AddFontFromFileTTF(path.c_str(), size, &config, ranges);
}

std::string systemFontDirectory() {
    std::string root;
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t length = 0;
    if (_dupenv_s(&value, &length, "WINDIR") == 0 && value) {
        root = value;
        std::free(value);
    }
#else
    if (const char* value = std::getenv("WINDIR"))
        root = value;
#endif
    return root.empty() ? root : root + "/Fonts";
}

}

}

using namespace detail;

Group::Group(std::shared_ptr<GroupData> data) : data_(std::move(data)) {}

Toggle Group::addToggle(ToggleConfig config) {
    auto node = makeNode<State<bool>, ToggleNode>(*data_, config.label, config.enabled);
    node->state = makeState<bool>(node, config.value);
    node->tooltip = std::move(config.tooltip);
    node->registry = data_->registry;
    node->path = joinPath(data_->path, config.label.empty() ? std::string("toggle") : config.label);
    persistAt(*data_->registry, node->path, node->state);
    return Toggle(node->state, node);
}

Keybind Toggle::addKeybind(Binding binding) const {
    auto node = std::static_pointer_cast<ToggleNode>(node_);
    auto entry = makeBinding(*node->registry, binding, node->flags);
    entry->target = node->state;
    node->keys.push_back(entry);
    persistAt(*node->registry, node->path + "/key", entry->binding);
    return Keybind(entry->binding, entry->active);
}

Value<Color> Toggle::addColor(Color color) const {
    auto node = std::static_pointer_cast<ToggleNode>(node_);
    auto state = std::make_shared<State<Color>>();
    state->value = color;
    state->initial = color;
    node->colors.push_back(state);
    persistAt(*node->registry, node->path + "/colour", state);
    return Value<Color>(state);
}

Group& Toggle::children() const {
    auto node = std::static_pointer_cast<ToggleNode>(node_);
    if (!node->childrenGroup) {
        node->children = std::make_shared<GroupData>();
        node->children->registry = node->registry;
        node->children->path = node->path;
        node->childrenGroup = std::make_unique<Group>(node->children);
    }
    return *node->childrenGroup;
}

Group& Toggle::options() const {
    auto node = std::static_pointer_cast<ToggleNode>(node_);
    if (!node->optionsGroup) {
        node->options = std::make_shared<GroupData>();
        node->options->registry = node->registry;
        node->options->path = node->path + "/options";
        node->optionsGroup = std::make_unique<Group>(node->options);
    }
    return *node->optionsGroup;
}

Value<int> Toggle::addStepper(StepperConfig config) const {
    auto node = std::static_pointer_cast<ToggleNode>(node_);
    StepperPart part;
    part.state = std::make_shared<State<int>>();
    part.state->value = config.value;
    part.state->initial = config.value;
    part.low = config.min;
    part.high = config.max;
    part.step = config.step;
    node->steppers.push_back(part);
    persistAt<int>(*node->registry, node->path + "/stepper", part.state, [low = config.min, high = config.max](const int& v) { return std::clamp(v, low, std::max(low, high)); });
    return Value<int>(part.state);
}

Value<int> Group::addStepper(StepperConfig config) {
    auto node = makeNode<State<int>, StepperNode>(*data_, config.label, config.enabled);
    node->part.state = makeState<int>(node, config.value);
    node->part.low = config.min;
    node->part.high = config.max;
    node->part.step = config.step;
    persist<int>(*data_, config.label, "stepper", node->part.state, [low = config.min, high = config.max](const int& v) { return std::clamp(v, low, std::max(low, high)); });
    return Value<int>(node->part.state);
}

Value<int> Group::addSliderInt(SliderIntConfig config) {
    auto node = makeNode<State<int>, SliderNode<int>>(*data_, config.label, config.enabled);
    node->state = makeState<int>(node, config.value);
    node->low = config.min;
    node->high = config.max;
    node->format = std::move(config.format);
    node->style = config.style;
    node->buttons = config.buttons;
    node->showRange = config.showRange;
    node->valueBelow = config.valueBelow;
    node->fillFromZero = config.fillFromZero;
    const std::weak_ptr<SliderNode<int>> weak = node;
    persist<int>(*data_, config.label, "slider", node->state, [weak](const int& v) {
        const auto locked = weak.lock();
        return locked ? locked->quantize(double(v)) : v;
    });
    return Value<int>(node->state);
}

Value<float> Group::addSliderFloat(SliderFloatConfig config) {
    auto node = makeNode<State<float>, SliderNode<float>>(*data_, config.label, config.enabled);
    node->state = makeState<float>(node, config.value);
    node->low = config.min;
    node->high = config.max;
    node->step = config.step;
    node->format = std::move(config.format);
    node->style = config.style;
    node->buttons = config.buttons;
    node->showRange = config.showRange;
    node->valueBelow = config.valueBelow;
    node->fillFromZero = config.fillFromZero;
    const std::weak_ptr<SliderNode<float>> weak = node;
    persist<float>(*data_, config.label, "slider", node->state, [weak](const float& v) {
        const auto locked = weak.lock();
        return locked ? locked->quantize(double(v)) : v;
    });
    return Value<float>(node->state);
}

Value<float> Group::addProgress(ProgressConfig config) {
    auto node = makeNode<State<float>, ProgressNode>(*data_, config.label, true);
    node->state = makeState<float>(node, config.value);
    node->showPercent = config.showPercent;
    return Value<float>(node->state);
}

Value<int> Group::addDropdown(DropdownConfig config) {
    auto node = makeNode<State<int>, DropdownNode>(*data_, config.label, config.enabled);
    node->single = makeState<int>(node, config.selected);
    node->items = std::move(config.items);
    const std::weak_ptr<DropdownNode> weak = node;
    persist<int>(*data_, node->flags->label, "dropdown", node->single, [weak](const int& v) {
        const auto locked = weak.lock();
        return locked ? std::clamp(v, 0, std::max(int(locked->items.size()) - 1, 0)) : v;
    });
    return Value<int>(node->single);
}

Value<std::vector<int>> Group::addMultiDropdown(MultiDropdownConfig config) {
    auto node = makeNode<State<std::vector<int>>, DropdownNode>(*data_, config.label, config.enabled);
    std::sort(config.selected.begin(), config.selected.end());
    node->multi = makeState<std::vector<int>>(node, config.selected);
    node->items = std::move(config.items);
    const std::weak_ptr<DropdownNode> weak = node;
    persist<std::vector<int>>(*data_, node->flags->label, "dropdown", node->multi, [weak](const std::vector<int>& v) {
        const auto locked = weak.lock();
        std::vector<int> result;
        for (const int index : v)
            if (locked && index >= 0 && index < int(locked->items.size()))
                result.push_back(index);
        std::sort(result.begin(), result.end());
        result.erase(std::unique(result.begin(), result.end()), result.end());
        return result;
    });
    return Value<std::vector<int>>(node->multi);
}

Value<Color> Group::addColor(ColorConfig config) {
    auto node = makeNode<State<Color>, ColorNode>(*data_, config.label, config.enabled);
    node->state = makeState<Color>(node, config.value);
    persist(*data_, config.label, "colour", node->state);
    return Value<Color>(node->state);
}

Keybind Group::addKeybind(KeybindConfig config) {
    auto node = makeNode<Flags, KeybindNode>(*data_, config.label, config.enabled);
    node->entry = makeBinding(*data_->registry, config.value, node->flags);
    persist(*data_, config.label, "key", node->entry->binding);
    return Keybind(node->entry->binding, node->entry->active);
}

Value<std::string> Group::addTextInput(TextInputConfig config) {
    auto node = makeNode<State<std::string>, TextInputNode>(*data_, config.label, config.enabled);
    node->state = makeState<std::string>(node, config.value);
    node->buffer = config.value;
    node->synced = config.value;
    node->placeholder = std::move(config.placeholder);
    node->icon = config.icon;
    node->password = config.password;
    node->state->persistent = !config.password;
    persist(*data_, config.label.empty() ? config.placeholder : config.label, "text", node->state);
    return Value<std::string>(node->state);
}

Value<std::string> Group::addInputRow(TextInputConfig input, std::vector<ButtonConfig> buttons) {
    auto node = makeNode<State<std::string>, InputRowNode>(*data_, input.label, input.enabled);
    node->state = makeState<std::string>(node, input.value);
    node->buffer = input.value;
    node->synced = input.value;
    node->placeholder = std::move(input.placeholder);
    node->buttons = std::move(buttons);
    persist(*data_, input.label.empty() ? node->placeholder : input.label, "text", node->state);
    return Value<std::string>(node->state);
}

List Group::addList(ListConfig config) {
    auto node = makeNode<State<int>, ListNode>(*data_, std::string(), config.enabled);
    node->state = makeState<int>(node, config.selected);
    node->items = std::move(config.items);
    node->placeholder = std::move(config.placeholder);
    node->summary = std::move(config.summary);
    node->visibleRows = std::max(config.visibleRows, 1);
    node->rowSize = std::max(config.rowHeight, listRowHeight);
    node->searchable = config.searchable;
    node->framed = config.framed;
    const std::weak_ptr<ListNode> weak = node;
    persist<int>(*data_, config.placeholder, "list", node->state, [weak](const int& v) {
        const auto locked = weak.lock();
        return locked ? std::clamp(v, 0, std::max(int(locked->items.size()) - 1, 0)) : v;
    });
    return List(node->state, node);
}

void List::setItems(std::vector<ListItem> items) const {
    std::static_pointer_cast<ListNode>(node_)->items = std::move(items);
}

const std::vector<ListItem>& List::items() const {
    return std::static_pointer_cast<ListNode>(node_)->items;
}

Item Group::addButton(ButtonConfig config) {
    auto node = makeNode<Flags, ButtonNode>(*data_, config.label, config.enabled);
    node->states.push_back(node->flags);
    node->buttons.push_back(std::move(config));
    return Item(node->flags);
}

std::vector<Item> Group::addButtonRow(std::vector<ButtonConfig> buttons) {
    auto node = makeNode<Flags, ButtonNode>(*data_, std::string(), true);
    std::vector<Item> items;
    for (ButtonConfig& config : buttons) {
        auto flags = std::make_shared<Flags>();
        flags->label = config.label;
        flags->enabled = config.enabled;
        node->states.push_back(flags);
        node->buttons.push_back(std::move(config));
        items.emplace_back(flags);
    }
    return items;
}

Label Group::addLabel(LabelConfig config) {
    auto node = makeNode<Flags, LabelNode>(*data_, config.text, true);
    node->value = std::move(config.value);
    node->dim = config.dim;
    node->bold = config.bold;
    node->compact = config.compact;
    node->valueDim = config.valueDim;
    return Label(node->flags, node);
}

void Label::setText(std::string value) const {
    setLabel(std::move(value));
}

void Label::setValue(std::string value) const {
    std::static_pointer_cast<LabelNode>(node_)->value = std::move(value);
}

Item Group::addHeading(HeadingConfig config) {
    auto node = makeNode<Flags, HeadingNode>(*data_, config.title, true);
    node->icon = config.icon;
    node->subtitle = std::move(config.subtitle);
    return Item(node->flags);
}

Item Group::addImage(ImageConfig config) {
    auto node = makeNode<Flags, ImageNode>(*data_, config.title, true);
    node->config = std::move(config);
    return Item(node->flags);
}

Color retint(const Color& designed, const Color& designedFor, const Color& accent) {
    float h0, s0, v0, ht, st, vt, ha, sa, va;
    toHsv(designedFor, h0, s0, v0);
    toHsv(designed, ht, st, vt);
    toHsv(accent, ha, sa, va);
    float turn = ht - h0;
    turn -= std::floor(turn + 0.5f);
    const float s = s0 > 0.0f ? std::clamp(sa * st / s0, 0.0f, 1.0f) : st;
    const float v = v0 > 0.0f ? std::clamp(va * vt / v0, 0.0f, 1.0f) : vt;
    return fromHsv(ha + turn, s, v, designed.a);
}

ImDrawList* Canvas::drawList() const {
    return frame_->dl;
}

float Canvas::scale() const {
    return frame_->scale;
}

void Canvas::text(ImVec2 pos, const Color& color, const std::string& value, bool bold) const {
    detail::text(*frame_, bold ? boldFont(*frame_) : regularFont(*frame_), pos, color, value);
}

float Canvas::textWidth(const std::string& value, bool bold) const {
    return measure(bold ? boldFont(*frame_) : regularFont(*frame_), value.c_str()).x;
}

Item Group::addCanvas(CanvasConfig config) {
    auto node = makeNode<Flags, CanvasNode>(*data_, std::string(), true);
    node->config = std::move(config);
    return Item(node->flags);
}

Item Group::addSeparator(bool accent) {
    auto node = makeNode<Flags, SeparatorNode>(*data_, std::string(), true);
    node->accent = accent;
    return Item(node->flags);
}

Item Group::addSpacing(float height) {
    auto node = makeNode<Flags, SpacingNode>(*data_, std::string(), true);
    node->height = height;
    return Item(node->flags);
}

Group& Group::addCollapsible(CollapsibleConfig config) {
    auto node = makeNode<State<bool>, ToggleNode>(*data_, config.label, true);
    node->state = makeState<bool>(node, config.open);
    node->registry = data_->registry;
    node->path = joinPath(data_->path, config.label);
    node->checkable = false;
    return Toggle(node->state, node).children();
}

void buildTree(GroupData& group, const std::string& base, std::vector<TreeItem>& source, std::vector<TreeEntry>& target) {
    for (TreeItem& item : source) {
        TreeEntry entry;
        entry.label = item.label;
        entry.path = joinPath(base, item.label);
        entry.open = item.open;
        if (item.children.empty()) {
            entry.colour = std::make_shared<State<Color>>();
            entry.colour->label = item.label;
            entry.colour->value = item.color;
            entry.colour->initial = item.color;
            persistAt(*group.registry, joinPath(group.path, entry.path), entry.colour);
        } else {
            buildTree(group, entry.path, item.children, entry.children);
        }
        target.push_back(std::move(entry));
    }
}

void treePaths(const std::vector<TreeEntry>& level, std::vector<std::string>& out) {
    for (const TreeEntry& entry : level) {
        if (entry.colour)
            out.push_back(entry.path);
        treePaths(entry.children, out);
    }
}

Tree Group::addTree(TreeConfig config) {
    auto node = makeNode<Flags, TreeNode>(*data_, std::string("tree"), true);
    node->visibleRows = std::max(config.visibleRows, 1);
    buildTree(*data_, std::string(), config.items, node->items);
    return Tree(node);
}

Value<Color> Tree::color(const std::string& path) const {
    auto node = std::static_pointer_cast<TreeNode>(node_);
    TreeEntry* entry = node->find(node->items, path);
    return entry && entry->colour ? Value<Color>(entry->colour) : Value<Color>(std::make_shared<State<Color>>());
}

std::vector<std::string> Tree::paths() const {
    std::vector<std::string> out;
    treePaths(std::static_pointer_cast<TreeNode>(node_)->items, out);
    return out;
}

struct LayoutPreviewNode : Node {
    std::weak_ptr<PageData> page;
    float height = 64.0f;

    float draw(Frame& f, ImVec2 pos, float width) override {
        const Theme& th = theme(f);
        const Color accent = accentOf(f);
        const float t = snap(f, 1.0f);
        const ImVec2 a(pos.x - t, pos.y + snap(f, 2.0f));
        const ImVec2 b(pos.x + width + t, a.y + snap(f, height));
        drawListFrame(f, a, b);
        const auto target = page.lock();
        if (!target || target->extent.x <= 0.0f || target->extent.y <= 0.0f)
            return b.y - pos.y + snap(f, 3.0f);
        const float inner = snap(f, 4.0f);
        const float scale = std::min((b.x - a.x - 2 * inner) / target->extent.x, (b.y - a.y - 2 * inner) / target->extent.y);
        const float originX = std::floor(a.x + (b.x - a.x - target->extent.x * scale) * 0.5f);
        const float originY = a.y + inner;
        ImGui::PushClipRect({a.x + t, a.y + t}, {b.x - t, b.y - t}, true);
        for (const auto& section : target->data) {
            if (!section->visible || section->layoutWidth <= 0.0f || !section->framed)
                continue;
            const bool lifted = target->drag >= 0 && target->data[std::size_t(target->drag)] == section;
            const ImVec2 sa(std::floor(originX + section->layout.x * scale), std::floor(originY + section->layout.y * scale));
            const ImVec2 sb(std::floor(originX + (section->layout.x + section->layoutWidth) * scale), std::floor(originY + (section->layout.y + std::max(section->height, 0.0f) + section->stretch) * scale));
            if (sb.x - sa.x < 3 * t || sb.y - sa.y < 3 * t)
                continue;
            fill(f, sa, sb, lifted ? mix(th.frameLine, accent, 0.5f) : th.frameLine);
            fill(f, {sa.x + t, sa.y + t}, {sb.x - t, sb.y - t}, th.outline);
            fillV(f, {sa.x + 2 * t, sa.y + 2 * t}, {sb.x - 2 * t, sb.y - 2 * t}, th.panelTop, th.panelBottom);
            fill(f, {sa.x + t, sa.y + t}, {sb.x - t, sa.y + 2 * t}, lifted ? mix(accent, {1.0f, 1.0f, 1.0f, 1.0f}, 0.4f) : accent);
        }
        ImGui::PopClipRect();
        return b.y - pos.y + snap(f, 3.0f);
    }
};

Item Group::addLayoutPreview(Page& page, float height) {
    auto node = makeNode<Flags, LayoutPreviewNode>(*data_, std::string(), true);
    node->page = page.data_;
    node->height = std::max(height, 16.0f);
    return Item(node->flags);
}

Roster Group::addRoster(std::vector<std::string> names) {
    auto node = makeNode<Flags, RosterNode>(*data_, std::string(), true);
    node->names = std::move(names);
    return Roster(node->flags, node);
}

void Roster::setNames(std::vector<std::string> names) const {
    std::static_pointer_cast<RosterNode>(node_)->names = std::move(names);
}

Section::Section(std::shared_ptr<SectionData> data) : Group(data->body), section_(std::move(data)) {}

Group& Section::pane(int index) {
    return *section_->paneGroups.at(std::size_t(index));
}

Value<int> Section::selectedPane() const {
    return Value<int>(section_->pane);
}

void Section::setTitle(std::string title) {
    section_->title = std::move(title);
}

void Section::setVisible(bool visible) {
    section_->visible = visible;
}

Page::Page(std::shared_ptr<PageData> data) : data_(std::move(data)) {}

Section& Page::addSection(SectionConfig config) {
    auto section = std::make_shared<SectionData>();
    section->body = std::make_shared<GroupData>();
    section->body->registry = data_->registry;
    std::string name = config.title;
    for (const std::string& label : config.panes)
        name += (name.empty() ? "" : "+") + label;
    section->body->path = joinPath(data_->path, name.empty() ? std::string("section") : name);
    section->title = std::move(config.title);
    section->column = config.column;
    section->fullWidth = config.fullWidth;
    section->framed = config.framed;
    for (std::string& label : config.panes) {
        auto pane = std::make_shared<GroupData>();
        pane->registry = data_->registry;
        pane->path = joinPath(section->body->path, label);
        section->panes.push_back(pane);
        section->paneGroups.push_back(std::make_unique<Group>(pane));
        section->paneLabels.push_back(std::move(label));
    }
    if (!section->panes.empty()) {
        const int count = int(section->panes.size());
        persistAt<int>(*data_->registry, section->body->path + "/@pane", section->pane, [count](const int& v) { return std::clamp(v, 0, count - 1); });
    }
    data_->data.push_back(section);
    data_->sections.push_back(std::make_unique<Section>(section));
    return *data_->sections.back();
}

Section& Page::addSection(std::string title) {
    SectionConfig config;
    config.title = std::move(title);
    return addSection(std::move(config));
}

void persistPage(Registry& registry, const std::shared_ptr<PageData>& page) {
    const std::weak_ptr<PageData> weak = page;
    Persisted entry;
    entry.key = uniqueKey(registry, joinPath(page->path, "@layout"));
    entry.alive = [weak] { return !weak.expired(); };
    entry.write = [weak](std::string& out) {
        const auto locked = weak.lock();
        out += '[';
        if (locked)
            for (std::size_t i = 0; i < locked->order.size(); ++i) {
                const int index = locked->order[i];
                out += i ? ", [" : "[";
                writeJson(out, index);
                out += ", ";
                writeJson(out, index >= 0 && index < int(locked->data.size()) ? locked->data[std::size_t(index)]->slot : -1);
                out += ']';
            }
        out += ']';
    };
    entry.read = [weak](const Json& json) {
        const auto locked = weak.lock();
        if (!locked || json.kind != Json::Kind::Array)
            return false;
        std::vector<int> order;
        std::vector<int> slots(locked->data.size(), -1);
        for (const Json& item : json.items) {
            int index = -1;
            int slot = -1;
            if (item.kind != Json::Kind::Array || item.items.size() != 2 || !readJson(item.items[0], index) || !readJson(item.items[1], slot))
                return false;
            if (index < 0 || index >= int(locked->data.size()) || std::find(order.begin(), order.end(), index) != order.end())
                continue;
            order.push_back(index);
            slots[std::size_t(index)] = std::clamp(slot, -1, 7);
        }
        locked->order = order;
        for (std::size_t i = 0; i < locked->data.size(); ++i)
            locked->data[i]->slot = slots[i];
        locked->drag = -1;
        return true;
    };
    entry.reset = [weak] {
        if (const auto locked = weak.lock()) {
            locked->order.clear();
            for (const auto& section : locked->data)
                section->slot = -1;
            locked->drag = -1;
        }
    };
    registry.persisted.push_back(std::move(entry));
}

void Page::resetLayout() {
    data_->order.clear();
    for (const auto& section : data_->data)
        section->slot = -1;
    data_->drag = -1;
}

Tab::Tab(std::shared_ptr<TabData> data) : data_(std::move(data)) {}

Page& Tab::addSubtab(std::string label, Icon icon) {
    if (data_->implicitPage) {
        data_->implicitPage = false;
        data_->data.front()->path = joinPath(data_->path, label);
        data_->data.front()->label = std::move(label);
        data_->data.front()->icon = icon;
        return *data_->pages.front();
    }
    auto page = std::make_shared<PageData>();
    page->registry = data_->registry;
    page->path = joinPath(data_->path, label);
    persistPage(*page->registry, page);
    page->label = std::move(label);
    page->icon = icon;
    data_->data.push_back(page);
    data_->pages.push_back(std::make_unique<Page>(page));
    return *data_->pages.back();
}

Section& Tab::addSection(SectionConfig config) {
    if (data_->pages.empty()) {
        addSubtab(std::string(), Icon::None);
        data_->implicitPage = true;
    }
    return data_->pages.front()->addSection(std::move(config));
}

Section& Tab::addSection(std::string title) {
    SectionConfig config;
    config.title = std::move(title);
    return addSection(std::move(config));
}

Value<int> Tab::selectedSubtab() const {
    return Value<int>(data_->selected);
}

void Tab::setLabel(std::string label) {
    data_->label = std::move(label);
}

void persistWindow(Registry& registry, const std::shared_ptr<WindowData>& window) {
    const std::weak_ptr<WindowData> weak = window;
    Persisted place;
    place.key = window->path + "/@position";
    place.alive = [weak] {
        const auto locked = weak.lock();
        return locked && locked->config.draggable && locked->placed && !locked->card();
    };
    place.write = [weak](std::string& out) {
        const auto locked = weak.lock();
        out += '[';
        writeJson(out, locked ? locked->position.x : 0.0f);
        out += ", ";
        writeJson(out, locked ? locked->position.y : 0.0f);
        out += ']';
    };
    place.read = [weak](const Json& json) {
        const auto locked = weak.lock();
        float x = 0.0f;
        float y = 0.0f;
        if (!locked || json.kind != Json::Kind::Array || json.items.size() != 2 || !readJson(json.items[0], x) || !readJson(json.items[1], y))
            return false;
        locked->position = {std::floor(x), std::floor(y)};
        locked->placed = true;
        return true;
    };
    place.reset = [weak] {
        if (const auto locked = weak.lock())
            locked->placed = false;
    };
    registry.persisted.push_back(std::move(place));
    if (window->panel)
        return;
    persistAt<int>(registry, window->path + "/@tab", window->selected, [weak](const int& v) {
        const auto locked = weak.lock();
        return locked ? std::clamp(v, 0, std::max(int(locked->data.size()) - 1, 0)) : v;
    });
}

Window::Window(std::shared_ptr<WindowData> data) : data_(std::move(data)) {}

Tab& Window::addTab(std::string label) {
    if (data_->implicitTab) {
        data_->implicitTab = false;
        data_->data.front()->path = joinPath(data_->path, label);
        data_->data.front()->label = std::move(label);
        return *data_->tabs.front();
    }
    auto tab = std::make_shared<TabData>();
    tab->registry = data_->lib->registry;
    tab->path = joinPath(data_->path, label);
    persistAt<int>(*tab->registry, joinPath(tab->path, "@subtab"), tab->selected, [weak = std::weak_ptr<TabData>(tab)](const int& v) {
        const auto locked = weak.lock();
        return locked ? std::clamp(v, 0, std::max(int(locked->data.size()) - 1, 0)) : v;
    });
    tab->label = std::move(label);
    data_->data.push_back(tab);
    data_->tabs.push_back(std::make_unique<Tab>(tab));
    return *data_->tabs.back();
}

Section& Window::addSection(SectionConfig config) {
    if (data_->tabs.empty()) {
        addTab(std::string());
        data_->implicitTab = true;
    }
    return data_->tabs.front()->addSection(std::move(config));
}

Section& Window::addSection(std::string title) {
    SectionConfig config;
    config.title = std::move(title);
    return addSection(std::move(config));
}

Value<int> Window::selectedTab() const {
    return Value<int>(data_->selected);
}

void Window::setTitle(std::string title) {
    data_->config.title = std::move(title);
}

void Window::setFooter(std::string title, std::string text, ImTextureID image) {
    data_->config.footerTitle = std::move(title);
    data_->config.footerText = std::move(text);
    data_->config.footerImage = image;
}

void Window::setVisible(bool visible) {
    data_->config.visible = visible;
}

void Window::setAccentColor(Color color) {
    data_->accent = color;
    data_->customAccent = true;
}

void Window::setOpacity(float opacity) {
    data_->config.opacity = std::clamp(opacity, 0.0f, 1.0f);
}

void Window::setSize(Vec2 size) {
    data_->size = {size.x, size.y};
}

void Window::setPosition(Vec2 position) {
    data_->position = {position.x, position.y};
    data_->placed = true;
}

void Window::setColumns(int columns) {
    data_->config.columns = std::clamp(columns, 1, 4);
}

void Window::setDraggable(bool draggable) {
    data_->config.draggable = draggable;
}

void Window::setResizable(bool resizable) {
    data_->config.resizable = resizable;
}

void Window::setTitleWave(bool wave) {
    data_->config.titleWave = wave;
}

void Window::setTopmost(bool topmost) {
    data_->config.topmost = topmost;
}

void Window::setSnap(float distance) {
    data_->config.snap = std::max(distance, 0.0f);
}

void Window::recenter() {
    data_->placed = false;
}

void Window::resetLayout() {
    for (const auto& tab : data_->data)
        for (const auto& page : tab->data) {
            page->order.clear();
            for (const auto& section : page->data)
                section->slot = -1;
            page->drag = -1;
        }
}

void Window::onClose(std::function<void()> callback) {
    data_->closed = std::move(callback);
}

bool Window::visible() const {
    return data_->config.visible;
}

Vec2 Window::size() const {
    return {data_->size.x, data_->size.y};
}

Vec2 Window::position() const {
    return {data_->position.x, data_->position.y};
}

Panel::Panel(std::shared_ptr<WindowData> data) : Group(data->panelBody), window_(std::move(data)) {}

void Panel::setTitle(std::string title) {
    window_->config.title = std::move(title);
}

void Panel::setVisible(bool visible) {
    window_->config.visible = visible;
}

void Panel::setPosition(Vec2 position) {
    window_->position = {position.x, position.y};
    window_->placed = true;
}

void Panel::setOpacity(float opacity) {
    window_->config.opacity = std::clamp(opacity, 0.0f, 1.0f);
}

void Panel::resetPosition() {
    window_->position = {window_->config.position.x, window_->config.position.y};
    window_->placed = true;
}

bool Panel::visible() const {
    return window_->config.visible;
}

Library::Library() : data_(std::make_shared<LibraryData>()) {}

Library::~Library() {
    shutdown();
}

bool Library::initialize(LibraryConfig config) {
    if (data_->ready || !ImGui::GetCurrentContext())
        return false;
    data_->config = std::move(config);
    data_->fonts = data_->config.fonts;
    ImGuiIO& io = ImGui::GetIO();
    if ((!data_->fonts.regular || !data_->fonts.bold) && !io.Fonts->IsBuilt()) {
        const std::string directory = data_->config.fontDirectory.empty() ? systemFontDirectory() : data_->config.fontDirectory;
        if (!directory.empty() && !data_->fonts.regular && !data_->fonts.bold) {
            if (io.Fonts->Fonts.empty())
                io.Fonts->AddFontDefault();
            std::vector<float> scales = {1.0f, 1.25f, 1.5f, 1.75f, 2.0f};
            if (std::find(scales.begin(), scales.end(), data_->config.scale) == scales.end())
                scales.push_back(data_->config.scale);
            for (const float scale : scales) {
                const float size = std::floor(assets::fontSize * scale + 0.5f);
                FontSet set{scale, loadFont(directory, assets::regularFontFile, size), loadFont(directory, assets::boldFontFile, size)};
                if (set.regular && set.bold)
                    data_->fontSets.push_back(set);
            }
            for (const FontSet& set : data_->fontSets)
                if (set.scale == data_->config.scale) {
                    data_->fonts = {set.regular, set.bold};
                    data_->ownsRegular = data_->ownsBold = true;
                }
        }
    }
    LibraryData* lib = data_.get();
    const auto point = [lib](const char* key, ImVec2 LibraryData::*member, bool watermark) {
        Persisted entry;
        entry.key = key;
        entry.alive = [] { return true; };
        entry.write = [lib, member, watermark](std::string& out) {
            const ImVec2 value = watermark ? ImVec2(lib->watermark.position.x, lib->watermark.position.y) : lib->*member;
            out += '[';
            writeJson(out, value.x);
            out += ", ";
            writeJson(out, value.y);
            out += ']';
        };
        entry.read = [lib, member, watermark](const Json& json) {
            float x = 0.0f;
            float y = 0.0f;
            if (json.kind != Json::Kind::Array || json.items.size() != 2 || !readJson(json.items[0], x) || !readJson(json.items[1], y))
                return false;
            if (watermark)
                lib->watermark.position = {x, y};
            else
                lib->*member = {x, y};
            return true;
        };
        entry.reset = [lib, member, watermark] {
            if (watermark)
                lib->watermark.position = {-1.0f, -1.0f};
            else
                lib->*member = {-1.0f, -1.0f};
        };
        lib->registry->persisted.push_back(std::move(entry));
    };
    point("overlays/watermark/@position", &LibraryData::noteAnchor, true);
    point("overlays/notifications/@anchor", &LibraryData::noteAnchor, false);
    data_->ready = true;
    return true;
}

void Library::shutdown() {
    if (!data_->ready)
        return;
    const LibraryConfig kept = data_->config;
    *data_ = LibraryData();
    data_->config.theme = kept.theme;
}

bool Library::initialized() const {
    return data_->ready;
}

Window& Library::createWindow(WindowConfig config) {
    auto window = std::make_shared<WindowData>();
    window->lib = data_.get();
    window->size = {config.size.x, config.size.y};
    window->visibility = config.visible && !config.animated ? 1.0f : 0.0f;
    window->selected->value = config.selectedTab;
    window->selected->initial = config.selectedTab;
    window->shownTab = config.selectedTab;
    window->path = uniqueKey(*data_->registry, !config.id.empty() ? config.id : config.title.empty() ? std::string("window") : config.title);
    window->config = std::move(config);
    persistWindow(*data_->registry, window);
    data_->data.push_back(window);
    data_->windows.push_back(std::make_unique<Window>(window));
    return *data_->windows.back();
}

Panel& Library::createPanel(PanelConfig config) {
    auto window = std::make_shared<WindowData>();
    window->lib = data_.get();
    window->panel = true;
    window->panelBody = std::make_shared<GroupData>();
    window->panelBody->registry = data_->registry;
    window->size = {config.width, 60.0f};
    window->config.title = std::move(config.title);
    window->config.position = config.position;
    window->config.visible = config.visible;
    window->config.draggable = config.draggable;
    window->config.resizable = false;
    window->visibility = config.visible ? 1.0f : 0.0f;
    window->path = uniqueKey(*data_->registry, window->config.title.empty() ? std::string("panel") : window->config.title);
    window->panelBody->path = window->path;
    persistWindow(*data_->registry, window);
    data_->data.push_back(window);
    data_->panels.push_back(std::make_unique<Panel>(window));
    return *data_->panels.back();
}

Panel& Library::createKeybindList(PanelConfig config) {
    Panel& panel = createPanel(std::move(config));
    GroupData& body = *data_->data.back()->panelBody;
    auto node = makeNode<Flags, KeybindRowsNode>(body, std::string(), true);
    node->registry = data_->registry;
    return panel;
}

void Library::setWatermark(WatermarkConfig config) {
    data_->watermark = std::move(config);
    data_->hasWatermark = true;
}

WatermarkConfig& Library::watermark() {
    return data_->watermark;
}

void Library::setNotificationHandle(bool visible) {
    data_->noteHandle = visible;
}

void Library::resetNotificationAnchor() {
    data_->noteAnchor = {-1.0f, -1.0f};
}

void Library::setTooltips(bool enabled) {
    data_->tooltips = enabled;
}

void Library::setConfirmScaryButtons(bool enabled) {
    data_->confirmScary = enabled;
}

void Library::notify(Notification notification) {
    Toast toast;
    toast.note = std::move(notification);
    data_->toasts.push_back(std::move(toast));
}

std::filesystem::path pathFromUtf8(const std::string& value) {
#if defined(__cpp_char8_t)
    return std::filesystem::path(std::u8string(value.begin(), value.end()));
#else
    return std::filesystem::u8path(value);
#endif
}

std::string utf8FromPath(const std::filesystem::path& value) {
#if defined(__cpp_char8_t)
    const std::u8string text = value.u8string();
    return std::string(text.begin(), text.end());
#else
    return value.u8string();
#endif
}

bool validConfigName(const std::string& name) {
    if (name.empty() || name.size() > 160 || name.front() == '/' || name.back() == '/' || name.find("//") != std::string::npos)
        return false;
    std::size_t start = 0;
    while (start <= name.size()) {
        const std::size_t stop = std::min(name.find('/', start), name.size());
        const std::string part = name.substr(start, stop - start);
        if (part.empty() || part == "." || part == ".." || part.back() == '.' || part.back() == ' ')
            return false;
        start = stop + 1;
    }
    for (const unsigned char c : name)
        if (c < 0x20 || std::strchr("<>:\"\\|?*", c))
            return false;
    return true;
}

std::filesystem::path configFile(const LibraryData& lib, const std::string& name) {
    if (!validConfigName(name))
        return {};
    return pathFromUtf8(lib.config.configDirectory.empty() ? std::string("configs") : lib.config.configDirectory) / pathFromUtf8(name + ".json");
}

bool readFile(const std::filesystem::path& file, std::string& out) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream)
        return false;
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    out = buffer.str();
    return !stream.bad();
}

bool configValues(const std::string& text, Json& root, const Json*& values) {
    if (!parseJson(text, root) || root.kind != Json::Kind::Object)
        return false;
    values = root.find("values");
    return values && values->kind == Json::Kind::Object;
}

std::string Library::exportConfig(const std::string& filter) const {
    std::string out = "{\n  \"blossom\": 1,\n  \"values\": {";
    bool first = true;
    for (const Persisted& entry : data_->registry->persisted) {
        if (!entry.alive() || (!filter.empty() && entry.key.compare(0, filter.size(), filter) != 0))
            continue;
        out += first ? "\n    " : ",\n    ";
        first = false;
        writeJson(out, entry.key);
        out += ": ";
        entry.write(out);
    }
    out += first ? "}\n}\n" : "\n  }\n}\n";
    return out;
}

bool Library::importConfig(const std::string& text) {
    Json root;
    const Json* values = nullptr;
    if (!configValues(text, root, values))
        return false;
    std::unordered_map<std::string, const Json*> lookup;
    for (const auto& field : values->fields)
        lookup[field.first] = &field.second;
    for (Persisted& entry : data_->registry->persisted) {
        if (!entry.alive())
            continue;
        const auto found = lookup.find(entry.key);
        if (found != lookup.end())
            entry.read(*found->second);
    }
    return true;
}

void Library::resetConfig(const std::string& filter) {
    for (Persisted& entry : data_->registry->persisted)
        if (entry.alive() && (filter.empty() || entry.key.compare(0, filter.size(), filter) == 0))
            entry.reset();
}

bool Library::saveConfig(const std::string& name, const std::string& filter) const {
    const std::filesystem::path file = configFile(*data_, name);
    if (file.empty())
        return false;
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::filesystem::path temporary = file;
    temporary += ".tmp";
    {
        std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
        if (!stream)
            return false;
        const std::string text = exportConfig(filter);
        stream.write(text.data(), std::streamsize(text.size()));
        if (!stream)
            return false;
    }
    std::filesystem::rename(temporary, file, error);
    if (error) {
        std::filesystem::remove(temporary, error);
        return false;
    }
    return true;
}

bool Library::loadConfig(const std::string& name) {
    const std::filesystem::path file = configFile(*data_, name);
    std::string text;
    return !file.empty() && readFile(file, text) && importConfig(text);
}

bool Library::checkConfig(const std::string& name) const {
    const std::filesystem::path file = configFile(*data_, name);
    std::string text;
    Json root;
    const Json* values = nullptr;
    return !file.empty() && readFile(file, text) && configValues(text, root, values);
}

bool Library::configExists(const std::string& name) const {
    const std::filesystem::path file = configFile(*data_, name);
    std::error_code error;
    return !file.empty() && std::filesystem::is_regular_file(file, error);
}

bool Library::deleteConfig(const std::string& name) const {
    const std::filesystem::path file = configFile(*data_, name);
    std::error_code error;
    return !file.empty() && std::filesystem::remove(file, error) && !error;
}

bool Library::renameConfig(const std::string& from, const std::string& to) const {
    const std::filesystem::path source = configFile(*data_, from);
    const std::filesystem::path target = configFile(*data_, to);
    std::error_code error;
    if (source.empty() || target.empty() || !std::filesystem::is_regular_file(source, error) || std::filesystem::exists(target, error))
        return false;
    std::filesystem::create_directories(target.parent_path(), error);
    std::filesystem::rename(source, target, error);
    return !error;
}

std::vector<std::string> Library::listConfigs(const std::string& folder) const {
    std::vector<std::string> names;
    if (!folder.empty() && !validConfigName(folder))
        return names;
    std::filesystem::path directory = pathFromUtf8(data_->config.configDirectory.empty() ? std::string("configs") : data_->config.configDirectory);
    if (!folder.empty())
        directory /= pathFromUtf8(folder);
    std::error_code error;
    for (std::filesystem::directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
        if (!it->is_regular_file(error) || it->path().extension() != ".json")
            continue;
        names.push_back(utf8FromPath(it->path().stem()));
    }
    std::sort(names.begin(), names.end(), [](const std::string& l, const std::string& r) {
        return std::lexicographical_compare(l.begin(), l.end(), r.begin(), r.end(), [](unsigned char a, unsigned char b) { return std::tolower(a) < std::tolower(b); });
    });
    return names;
}

std::string Library::configDirectory() const {
    return data_->config.configDirectory;
}

Theme& Library::theme() {
    return data_->config.theme;
}

const Fonts& Library::fonts() const {
    return data_->fonts;
}

void Library::setScale(float scale) {
    if (data_->fontSets.empty()) {
        data_->config.scale = std::max(scale, 0.5f);
        return;
    }
    const FontSet* best = &data_->fontSets.front();
    for (const FontSet& set : data_->fontSets)
        if (std::fabs(set.scale - scale) < std::fabs(best->scale - scale))
            best = &set;
    data_->config.scale = best->scale;
    data_->fonts = {best->regular, best->bold};
}

float Library::scale() const {
    return data_->config.scale;
}

void Library::render() {
    if (!data_->ready || !ImGui::GetCurrentContext())
        return;
    LibraryData& lib = *data_;
    lib.dt = ImGui::GetIO().DeltaTime;
    lib.time += double(lib.dt);
    lib.effectTime += double(lib.dt) * double(std::max(lib.config.theme.shimmerSpeed, 0.0f));
    ++lib.frame;
    if (!lib.fitted) {
        lib.fitted = true;
        lib.patched = false;
        for (const FontSet& set : lib.fontSets) {
            const float unit = std::max(std::floor(set.scale + 0.5f), 1.0f);
            fitGlyphs(set.regular, unit, false);
            nudgeGlyph(set.regular, 'y', 0.0f, 5.0f * unit, -unit);
            nudgeGlyph(set.regular, 'W', 0.0f, 13.0f * unit);
            nudgeGlyph(set.regular, '\'', -unit, 0.0f);
            nudgeGlyph(set.regular, '(', -unit, 0.0f);
            nudgeGlyph(set.regular, ')', -unit, 0.0f);
            nudgeGlyph(set.regular, '+', unit, 0.0f);
            nudgeGlyph(set.regular, '_', -2.0f * unit, 0.0f);
            fitGlyphs(set.bold, unit, true);
            nudgeGlyph(set.bold, '@', -unit, 0.0f);
            nudgeGlyph(set.bold, '_', -2.0f * unit, 0.0f);
            if (set.scale != 1.0f)
                continue;
            lib.patched = true;
            for (const assets::GlyphPatch& patch : assets::glyphPatches)
                nudgeGlyph(patch.bold ? set.bold : set.regular, static_cast<ImWchar>(patch.symbol), 0.0f, float(patch.width + 1));
        }
    }
    updateBindings(lib);
    for (std::size_t i = 0; i < lib.data.size(); ++i)
        drawWindow(lib, *lib.data[i]);
    drawWatermark(lib);
    drawToasts(lib);
    drawTooltip(lib);
    if (lib.frame % 600 == 0)
        for (auto it = lib.anims.begin(); it != lib.anims.end();)
            it = lib.frame - it->second.frame > 600 ? lib.anims.erase(it) : std::next(it);
}

}
