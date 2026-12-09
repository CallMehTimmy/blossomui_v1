#include "app/figure.hpp"
#include "ui/ui.hpp"

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <d3d11.h>
#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

IDXGISwapChain* chain = nullptr;
ID3D11Device* device = nullptr;
ID3D11DeviceContext* context = nullptr;
ID3D11RenderTargetView* target = nullptr;
UINT pendingWidth = 0;
UINT pendingHeight = 0;

void makeTarget() {
    ID3D11Texture2D* back = nullptr;
    chain->GetBuffer(0, IID_PPV_ARGS(&back));
    device->CreateRenderTargetView(back, nullptr, &target);
    back->Release();
}

LRESULT WINAPI proc(HWND window, UINT message, WPARAM wide, LPARAM lparam) {
    if (ImGui_ImplWin32_WndProcHandler(window, message, wide, lparam))
        return 1;
    if (message == WM_SIZE && wide != SIZE_MINIMIZED) {
        pendingWidth = LOWORD(lparam);
        pendingHeight = HIWORD(lparam);
        return 0;
    }
    if (message == WM_SYSCOMMAND && (wide & 0xfff0) == SC_KEYMENU)
        return 0;
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wide, lparam);
}

ImTextureID makeTexture(const std::vector<uint32_t>& pixels, int width, int height) {
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = UINT(width);
    desc.Height = UINT(height);
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{pixels.data(), UINT(width * 4), 0};
    ID3D11Texture2D* texture = nullptr;
    ID3D11ShaderResourceView* view = nullptr;
    if (FAILED(device->CreateTexture2D(&desc, &data, &texture)))
        return ImTextureID{};
    device->CreateShaderResourceView(texture, nullptr, &view);
    texture->Release();
    return reinterpret_cast<ImTextureID>(view);
}

uint32_t rgba(int r, int g, int b) {
    return 0xFF000000u | (uint32_t(b) << 16) | (uint32_t(g) << 8) | uint32_t(r);
}

std::vector<uint32_t> gameIconPixels(const ui::Color& accent) {
    static const char* const rows[] = {
        "....kkkk....",
        "...kttttk...",
        "....kttk....",
        "...kbbbbk...",
        "..kbhbdbbk..",
        ".kbhbdddbsk.",
        ".kbhbdbbbsk.",
        ".kbbbdddbsk.",
        ".kbbbbbdbsk.",
        ".kbbbdddbsk.",
        "..kssbdbssk.",
        "...kkkkkkk..",
    };
    const ui::Color designedFor{224.0f / 255.0f, 110.0f / 255.0f, 61.0f / 255.0f, 1.0f};
    const auto paint = [&](int r, int g, int b) {
        const ui::Color c = ui::retint({float(r) / 255.0f, float(g) / 255.0f, float(b) / 255.0f, 1.0f}, designedFor, accent);
        return rgba(int(c.r * 255.0f + 0.5f), int(c.g * 255.0f + 0.5f), int(c.b * 255.0f + 0.5f));
    };
    const uint32_t outline = paint(40, 18, 8), tie = paint(150, 75, 38), body = paint(224, 110, 61), light = paint(252, 178, 120), dark = paint(165, 72, 34), sign = paint(255, 236, 200), back = paint(30, 20, 16);
    std::vector<uint32_t> pixels;
    for (const char* row : rows)
        for (int x = 0; x < 12; ++x) {
            switch (row[x]) {
            case 'k': pixels.push_back(outline); break;
            case 't': pixels.push_back(tie); break;
            case 'b': pixels.push_back(body); break;
            case 'h': pixels.push_back(light); break;
            case 's': pixels.push_back(dark); break;
            case 'd': pixels.push_back(sign); break;
            default: pixels.push_back(back); break;
            }
        }
    return pixels;
}

struct AccentIcon {
    ID3D11Texture2D* texture = nullptr;
    ID3D11ShaderResourceView* view = nullptr;
    ui::Color painted{-1.0f, -1.0f, -1.0f, -1.0f};

    AccentIcon() = default;
    AccentIcon(const AccentIcon&) = delete;
    AccentIcon& operator=(const AccentIcon&) = delete;
    ~AccentIcon() {
        if (view)
            view->Release();
        if (texture)
            texture->Release();
    }

    ImTextureID id(const ui::Color& accent) {
        if (!texture && device) {
            const std::vector<uint32_t> pixels = gameIconPixels(accent);
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = 12;
            desc.Height = 12;
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            D3D11_SUBRESOURCE_DATA data{pixels.data(), 12 * 4, 0};
            if (SUCCEEDED(device->CreateTexture2D(&desc, &data, &texture)))
                device->CreateShaderResourceView(texture, nullptr, &view);
            painted = accent;
        }
        return reinterpret_cast<ImTextureID>(view);
    }

    void follow(const ui::Color& accent) {
        if (!texture || !context || accent == painted)
            return;
        const std::vector<uint32_t> pixels = gameIconPixels(accent);
        context->UpdateSubresource(texture, 0, nullptr, pixels.data(), 12 * 4, 0);
        painted = accent;
    }
};

ImTextureID noiseTexture(int width, int height, uint32_t seed, uint32_t tint) {
    std::vector<uint32_t> pixels(std::size_t(width * height));
    for (uint32_t& pixel : pixels) {
        seed = seed * 1664525u + 1013904223u;
        const uint32_t v = 60 + ((seed >> 24) % 120);
        pixel = rgba(int(v * (tint & 255) / 255), int(v * ((tint >> 8) & 255) / 255), int(v * ((tint >> 16) & 255) / 255));
    }
    return makeTexture(pixels, width, height);
}

std::filesystem::path exeDirectory() {
    wchar_t buffer[MAX_PATH];
    const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(std::wstring(buffer, length)).parent_path();
}

std::string utf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
}

std::string userName() {
    wchar_t buffer[128];
    const DWORD length = GetEnvironmentVariableW(L"USERNAME", buffer, 128);
    if (length == 0 || length >= 128)
        return "blossom";
    std::string out;
    for (DWORD i = 0; i < length; ++i)
        out += buffer[i] < 128 ? char(buffer[i]) : '?';
    return out;
}

struct ConfigStamp {
    std::filesystem::file_time_type written;
    std::uintmax_t size = 0;
    bool valid = false;
};

struct Meta {
    std::string fallback = "default";
    std::string current = "default";
    std::vector<std::string> shared;
};

Meta readMeta(const std::filesystem::path& file) {
    Meta meta;
    std::ifstream stream(file);
    std::string line;
    while (std::getline(stream, line)) {
        const std::size_t split = line.find('=');
        if (split == std::string::npos)
            continue;
        const std::string key = line.substr(0, split);
        const std::string value = line.substr(split + 1);
        if (key == "default" && !value.empty())
            meta.fallback = value;
        else if (key == "current" && !value.empty())
            meta.current = value;
        else if (key == "shared") {
            std::size_t start = 0;
            while (start < value.size()) {
                const std::size_t stop = std::min(value.find('|', start), value.size());
                if (stop > start)
                    meta.shared.push_back(value.substr(start, stop - start));
                start = stop + 1;
            }
        }
    }
    return meta;
}

void writeMeta(const std::filesystem::path& file, const Meta& meta) {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream stream(file, std::ios::trunc);
    stream << "default=" << meta.fallback << "\ncurrent=" << meta.current << "\nshared=";
    for (std::size_t i = 0; i < meta.shared.size(); ++i)
        stream << (i ? "|" : "") << meta.shared[i];
    stream << "\n";
}

std::string trim(const std::string& value) {
    const std::size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return {};
    return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}

struct Settings {
    ui::Keybind menuKey;
    ui::Value<int> scale;
    ui::Toggle animations;
    ui::Value<float> animationSpeed;
    ui::Toggle tooltips;
    ui::Toggle confirm;
    ui::Toggle saveOnExit;
    ui::Value<int> onStartup;
    ui::Value<int> autosave;
    ui::Value<float> zoomies;
    ui::Value<int> tabPresses;
    ui::Toggle notifications;
    ui::Value<float> staysFor;
    ui::Value<std::vector<int>> which;
    ui::Toggle watermark;
    ui::Toggle hotkeys;
    ui::Toggle gallery;
    ui::Value<int> watermarkOpacity;
    ui::Value<int> hotkeysOpacity;
    ui::Value<int> galleryOpacity;
    ui::Toggle showFps;
    ui::Toggle showTime;
    ui::Toggle topmost;
    ui::Toggle snap;
    ui::Value<int> magnetism;
    ui::Value<int> opacity;
    ui::Toggle wiggle;
    ui::Value<int> preset;
    ui::Value<std::string> themeName;
    ui::Tree tree;
    ui::Toggle shimmer;
    ui::Value<float> shimmerSpeed;
    ui::Toggle grid;
    ui::Value<int> gridStrength;
    ui::Toggle gradient;
    ui::Value<int> gradientDepth;
    ui::Value<int> outline;
    ui::Value<int> rowContrast;
    ui::Toggle titleWave;
    ui::Value<int> edgeFade;
    ui::Value<float> tooltipDelay;
    ui::Value<int> columns;
    ui::Value<int> gap;
    ui::Value<int> padding;
    ui::Value<std::string> configName;
    ui::List configs;
};

struct EspPreview {
    figure::Model model;
    figure::View drawn;
    figure::Bounds bounds;
    std::vector<uint32_t> pixels;
    ID3D11Texture2D* texture = nullptr;
    ID3D11ShaderResourceView* view = nullptr;
    int width = 0;
    int height = 0;
    bool fresh = false;
    float yaw = figure::Model::defaultYaw;
    float roll = 0.0f;
    float zoom = 1.0f;
    bool resetting = false;
    ui::Toggle box;
    ui::Toggle name;
    ui::Toggle healthBar;
    ui::Toggle healthNumber;
    ui::Toggle tags;
    ui::Toggle glow;
    ui::Toggle peekaboo;
    ui::Toggle boxCorners;
    ui::Toggle boxFilled;
    ui::Toggle barByHealth;
    ui::Value<int> health;
    ui::Value<int> paint;
    ui::Value<int> seeThrough;
    ui::Value<ui::Color> paintColour;
    ui::Value<ui::Color> boxColour;
    ui::Value<ui::Color> nameColour;
    ui::Value<ui::Color> barColour;
    ui::Value<ui::Color> numberColour;
    ui::Value<ui::Color> tagColour;
    ui::Value<std::vector<int>> tagList;

    static constexpr const char* tagNames[] = {"Scoped", "Armor", "Reloading", "Flashed", "Defusing"};

    EspPreview() = default;
    EspPreview(const EspPreview&) = delete;
    EspPreview& operator=(const EspPreview&) = delete;
    ~EspPreview() { release(); }

    void release() {
        if (view)
            view->Release();
        if (texture)
            texture->Release();
        view = nullptr;
        texture = nullptr;
        width = height = 0;
    }

    void upload(int w, int h) {
        if (!device || !context || w <= 0 || h <= 0)
            return;
        if (w != width || h != height || !texture) {
            release();
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = UINT(w);
            desc.Height = UINT(h);
            desc.MipLevels = 1;
            desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.Usage = D3D11_USAGE_DYNAMIC;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            if (FAILED(device->CreateTexture2D(&desc, nullptr, &texture)))
                return;
            device->CreateShaderResourceView(texture, nullptr, &view);
            width = w;
            height = h;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(texture, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
            return;
        for (int y = 0; y < h; ++y)
            std::memcpy(static_cast<unsigned char*>(mapped.pData) + std::size_t(y) * mapped.RowPitch, pixels.data() + std::size_t(y) * std::size_t(w), std::size_t(w) * 4);
        context->Unmap(texture, 0);
    }

    static ImU32 colour(const ui::Color& c, float alpha = 1.0f) {
        return ImGui::ColorConvertFloat4ToU32({c.r, c.g, c.b, c.a * alpha});
    }

    void steer(const ui::CanvasInput& input) {
        const float dt = std::min(ImGui::GetIO().DeltaTime, 0.1f);
        if (input.doubleClicked)
            resetting = true;
        if (input.dragging && (input.delta.x != 0.0f || input.delta.y != 0.0f)) {
            yaw += input.delta.x * 0.01f;
            resetting = false;
        }
        if (input.rightDragging && (input.delta.x != 0.0f || input.delta.y != 0.0f)) {
            roll += input.delta.x * 0.01f;
            resetting = false;
        }
        if (input.wheel != 0.0f) {
            zoom = std::clamp(zoom * std::pow(1.12f, input.wheel), 0.5f, 2.5f);
            resetting = false;
        }
        if (resetting) {
            constexpr float tau = 6.2831853f;
            yaw = figure::Model::defaultYaw + std::remainder(yaw - figure::Model::defaultYaw, tau);
            roll = std::remainder(roll, tau);
            const float k = 1.0f - std::exp(-14.0f * dt);
            yaw += (figure::Model::defaultYaw - yaw) * k;
            roll += (0.0f - roll) * k;
            zoom += (1.0f - zoom) * k;
            if (std::fabs(yaw - figure::Model::defaultYaw) < 0.001f && std::fabs(roll) < 0.001f && std::fabs(zoom - 1.0f) < 0.001f) {
                yaw = figure::Model::defaultYaw;
                roll = 0.0f;
                zoom = 1.0f;
                resetting = false;
            }
        }
    }

    void draw(const ui::Canvas& canvas) {
        steer(canvas.input());
        ImDrawList* dl = canvas.drawList();
        const ImVec2 a = canvas.topLeft();
        const ImVec2 b = canvas.bottomRight();
        const float s = canvas.scale();
        const auto snap = [s](float v) { return std::floor(v * s + 0.5f); };
        const float t = std::max(snap(1.0f), 1.0f);
        const ImU32 dot = IM_COL32(34, 34, 34, 255);
        for (float y = a.y + snap(7.0f); y < b.y; y += snap(8.0f))
            for (float x = a.x + snap(7.0f); x < b.x; x += snap(8.0f))
                dl->AddRectFilled({x, y}, {x + t, y + t}, dot);

        const int w = int(b.x - a.x);
        const int h = int(b.y - a.y);
        const ui::Color paintC = paintColour.get();
        figure::View next;
        next.yaw = yaw;
        next.roll = roll;
        next.zoom = zoom;
        next.paint = !glow.get() ? figure::Paint::Textured : paint.get() == 1 ? figure::Paint::Gradient : paint.get() == 2 ? figure::Paint::Shaded : figure::Paint::Flat;
        next.red = paintC.r;
        next.green = paintC.g;
        next.blue = paintC.b;
        next.opacity = glow.get() ? paintC.a * float(seeThrough.get()) / 100.0f : 1.0f;
        next.wall = peekaboo.get() && glow.get() ? 0.42f : 0.0f;
        next.wallOpacity = 1.0f;
        if (!fresh || !(next == drawn) || w != width || h != height) {
            bounds = model.render(next, w, h, pixels);
            upload(w, h);
            drawn = next;
            fresh = true;
        }
        if (!bounds.valid || !view)
            return;

        const float x0 = a.x + std::floor(bounds.x0) - t;
        const float x1 = a.x + std::floor(bounds.x1) + t;
        const float y0 = a.y + std::floor(bounds.y0) - t;
        const float y1 = a.y + std::floor(bounds.y1) + t;
        if (next.wall > 0.0f) {
            const float top = a.y + std::floor(bounds.y1 - (bounds.y1 - bounds.y0) * next.wall);
            dl->AddRectFilled({a.x, top}, b, IM_COL32(24, 22, 25, 255));
            dl->AddRectFilled({a.x, top}, {b.x, top + t}, IM_COL32(58, 54, 58, 255));
        }
        dl->AddImage(reinterpret_cast<ImTextureID>(view), a, {a.x + float(width), a.y + float(height)});

        const int hp = std::clamp(health.get(), 0, 100);
        if (box.get()) {
            const ImU32 c = colour(boxColour.get());
            if (boxFilled.get())
                dl->AddRectFilled({x0 + t, y0 + t}, {x1, y1}, colour(boxColour.get(), 0.12f));
            if (boxCorners.get()) {
                const float lx = std::floor((x1 - x0) * 0.25f);
                const float ly = std::floor((y1 - y0) * 0.25f);
                dl->AddRectFilled({x0, y0}, {x0 + lx, y0 + t}, c);
                dl->AddRectFilled({x1 + t - lx, y0}, {x1 + t, y0 + t}, c);
                dl->AddRectFilled({x0, y1}, {x0 + lx, y1 + t}, c);
                dl->AddRectFilled({x1 + t - lx, y1}, {x1 + t, y1 + t}, c);
                dl->AddRectFilled({x0, y0}, {x0 + t, y0 + ly}, c);
                dl->AddRectFilled({x1, y0}, {x1 + t, y0 + ly}, c);
                dl->AddRectFilled({x0, y1 + t - ly}, {x0 + t, y1 + t}, c);
                dl->AddRectFilled({x1, y1 + t - ly}, {x1 + t, y1 + t}, c);
            } else {
                dl->AddRectFilled({x0, y0}, {x1 + t, y0 + t}, c);
                dl->AddRectFilled({x0, y1}, {x1 + t, y1 + t}, c);
                dl->AddRectFilled({x0, y0}, {x0 + t, y1 + t}, c);
                dl->AddRectFilled({x1, y0}, {x1 + t, y1 + t}, c);
            }
        }
        const float barRight = x0 - snap(4.0f);
        const float barLeft = barRight - snap(2.0f);
        const float barBottom = y1 + t;
        const float barTop = barBottom - std::floor(float(hp) / 100.0f * (barBottom - y0) + 0.5f);
        if (healthBar.get()) {
            const ui::Color c = barByHealth.get() ? ui::Color{std::min(2.0f - 2.0f * float(hp) / 100.0f, 1.0f), std::min(2.0f * float(hp) / 100.0f, 1.0f), 0.25f, 1.0f} : barColour.get();
            dl->AddRectFilled({barLeft, barTop}, {barRight, barBottom}, colour(c));
        }
        if (healthNumber.get()) {
            const std::string number = std::to_string(hp);
            canvas.text({barLeft - snap(3.0f) - canvas.textWidth(number), barTop - snap(7.0f)}, numberColour.get(), number);
        }
        if (name.get()) {
            const std::string label = "sleepy kitty";
            canvas.text({std::floor((x0 + x1) * 0.5f + snap(2.0f) - canvas.textWidth(label) * 0.5f), y0 - snap(17.0f)}, nameColour.get(), label);
        }
        if (tags.get()) {
            std::vector<int> shown = tagList.get();
            std::sort(shown.begin(), shown.end());
            float y = y0;
            for (int index : shown) {
                if (index < 0 || index >= int(std::size(tagNames)))
                    continue;
                canvas.text({x1 + snap(7.0f), y}, tagColour.get(), tagNames[index]);
                y += snap(11.0f);
            }
        }
    }
};

struct Preset {
    const char* name;
    ui::Color accent;
    ui::Color window;
    ui::Color page;
    ui::Color panel;
    ui::Color well;
};

const Preset presets[] = {
    {"Blossom", {0.910f, 0.388f, 0.561f, 1.0f}, {0.122f, 0.106f, 0.114f, 1.0f}, {0.071f, 0.063f, 0.067f, 1.0f}, {0.098f, 0.086f, 0.094f, 1.0f}, {0.051f, 0.043f, 0.051f, 1.0f}},
    {"Classic", {0.878f, 0.431f, 0.239f, 1.0f}, {0.114f, 0.114f, 0.114f, 1.0f}, {0.067f, 0.067f, 0.067f, 1.0f}, {0.090f, 0.086f, 0.090f, 1.0f}, {0.047f, 0.043f, 0.051f, 1.0f}},
    {"Midnight", {0.388f, 0.553f, 0.957f, 1.0f}, {0.098f, 0.106f, 0.129f, 1.0f}, {0.055f, 0.059f, 0.078f, 1.0f}, {0.078f, 0.082f, 0.106f, 1.0f}, {0.039f, 0.043f, 0.059f, 1.0f}},
    {"Mint", {0.380f, 0.839f, 0.616f, 1.0f}, {0.102f, 0.118f, 0.110f, 1.0f}, {0.059f, 0.071f, 0.063f, 1.0f}, {0.082f, 0.098f, 0.090f, 1.0f}, {0.039f, 0.051f, 0.047f, 1.0f}},
};

struct App {
    HWND hwnd = nullptr;
    ui::Library library;
    ui::Window* card = nullptr;
    ui::Window* menu = nullptr;
    ui::Panel* keybinds = nullptr;
    ui::Panel* spectators = nullptr;
    ui::Tab* settingsTab = nullptr;
    int settingsIndex = 0;
    Settings s;
    EspPreview preview;
    AccentIcon gameIcon;
    Meta meta;
    std::filesystem::path metaFile;
    std::vector<std::string> configNames;
    std::map<std::string, ConfigStamp> stamps;
    std::string user;
    ui::Value<float> startupProgress;
    ui::Value<float> signingProgress;
    ui::Value<float> loaderProgress;
    ui::Value<std::string> license;
    ui::Toggle runGame;
    ui::Toggle silentLaunch;
    int stage = 0;
    float timer = 0.0f;
    float autosaveTimer = 0.0f;
    float refreshTimer = 0.0f;
    bool wasBrowsing = false;
    int lastScale = -1;
    bool closing = false;
    int pingCount = 0;

    void toast(int category, std::string title, std::string text) {
        if (s.notifications.get() == false)
            return;
        const std::vector<int>& allowed = s.which.get();
        if (std::find(allowed.begin(), allowed.end(), category) == allowed.end())
            return;
        library.notify({.title = std::move(title), .text = std::move(text), .duration = s.staysFor.get()});
    }

    std::string selectedConfig() const {
        const int index = s.configs.get();
        return index >= 0 && index < int(configNames.size()) ? configNames[std::size_t(index)] : std::string();
    }

    void refreshConfigs(const std::string& select = {}) {
        const std::string keep = select.empty() ? selectedConfig() : select;
        configNames = library.listConfigs();
        std::vector<ui::ListItem> items;
        const std::filesystem::path folder = std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(library.configDirectory().c_str())));
        for (const std::string& name : configNames) {
            std::error_code error;
            const std::filesystem::path file = folder / std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>((name + ".json").c_str())));
            const auto written = std::filesystem::last_write_time(file, error);
            const auto size = std::filesystem::file_size(file, error);
            ConfigStamp& stamp = stamps[name];
            if (stamp.written != written || stamp.size != size) {
                stamp = {written, size, library.checkConfig(name)};
            }
            std::string tag;
            if (name == meta.fallback)
                tag = "DEFAULT";
            else if (!stamp.valid)
                tag = "OOPS";
            else if (std::find(meta.shared.begin(), meta.shared.end(), name) != meta.shared.end())
                tag = "SHARED";
            items.push_back({name, tag});
        }
        s.configs.setItems(items);
        const auto found = std::find(configNames.begin(), configNames.end(), keep);
        s.configs.set(found != configNames.end() ? int(found - configNames.begin()) : std::clamp(s.configs.get(), 0, std::max(int(configNames.size()) - 1, 0)));
    }

    void saveMeta() {
        writeMeta(metaFile, meta);
    }

    std::string freshName(const std::string& base) const {
        if (!library.configExists(base))
            return base;
        for (int i = 2; i < 1000; ++i) {
            const std::string candidate = base + " " + std::to_string(i);
            if (!library.configExists(candidate))
                return candidate;
        }
        return base + " " + std::to_string(std::time(nullptr));
    }

    std::string themePrefix() const {
        return "menu/Settings/Menu/theme/";
    }

    void applyPreset(int index) {
        const Preset& p = presets[std::clamp(index, 0, int(std::size(presets)) - 1)];
        s.tree.color("accent/Accent").set(p.accent);
        s.tree.color("window/Window").set(p.window);
        s.tree.color("window/Page").set(p.page);
        s.tree.color("window/Panel").set(p.panel);
        s.tree.color("window/Well").set(p.well);
        s.tree.color("window/Popup").set(p.panel);
    }

    void build();
    void buildControls(ui::Window& window);
    void buildOtherTabs(ui::Window& window);
    void buildSettings(ui::Window& window);
    void buildCard();
    void sync();
    void step(float dt);
};

void App::buildCard() {
    ui::WindowConfig config{.title = "Blossom", .id = "card", .size = {236.0f, 0.0f}, .columns = 2, .columnWeights = {212.0f, 131.0f}, .resizable = false, .autoHeight = true, .controls = true, .tabStrip = false};
    card = &library.createWindow(config);
    card->selectedTab().setPersistent(false);
    card->onClose([this] { closing = true; });

    ui::Section& starting = card->addTab("starting").addSection({.fullWidth = true, .framed = false});
    starting.addHeading({.title = "starting up", .subtitle = "checking for updates"});
    starting.addSeparator(true);
    startupProgress = starting.addProgress({.label = "fetching modules..", .value = 0.0f});

    ui::Section& login = card->addTab("login").addSection({.fullWidth = true, .framed = false});
    login.addSpacing(4.0f);
    login.addHeading({.title = "sign in", .subtitle = "enter your license to continue"});
    login.addSpacing(7.0f);
    login.addSeparator(true);
    login.addSpacing(3.0f);
    login.addLabel({.text = "license", .compact = true});
    login.addSpacing(2.0f);
    license = login.addTextInput({.placeholder = "paste your license here"});
    license.setPersistent(false);
    login.addSpacing(1.0f);
    login.addButton({.label = "login", .onClick = [this] {
                         if (trim(license.get()).empty()) {
                             library.notify({.title = "Blossom", .text = "enter your license first", .duration = 3.0f});
                             return;
                         }
                         stage = 2;
                         timer = 0.0f;
                         card->selectedTab().set(2);
                         card->setSize({236.0f, 0.0f});
                     },
                     .style = ui::ButtonStyle::Accent});
    login.addSpacing(-1.0f);

    ui::Section& signing = card->addTab("signing").addSection({.fullWidth = true, .framed = false});
    signing.addHeading({.title = "signing in", .subtitle = "checking your license"});
    signing.addSeparator(true);
    signingProgress = signing.addProgress({.label = "preparing", .value = 0.0f});

    ui::Tab& loader = card->addTab("loader");
    ui::Section& games = loader.addSection({.title = "games", .column = 0});
    games.addList({.items = {{"rob run", "undetected", gameIcon.id(library.theme().accent)}}, .selected = 0, .visibleRows = 6, .rowHeight = 19.0f, .framed = false});
    ui::Section& details = loader.addSection({.title = "details", .column = 1});
    details.addLabel({.text = "rob run", .value = "build 1.0.0", .dim = false, .bold = true, .valueDim = true});
    details.addLabel({.text = "status", .value = "undetected", .compact = true});
    details.addLabel({.text = "expires in", .value = "lifetime", .compact = true});
    char today[16];
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    std::strftime(today, sizeof today, "%d/%m/%Y", &local);
    details.addLabel({.text = "updated", .value = today, .compact = true});
    details.addSeparator();
    details.addLabel({.text = "launch options", .compact = true});
    runGame = details.addToggle({.label = "run game", .value = true});
    silentLaunch = details.addToggle({.label = "silent launch", .value = false});
    details.addButtonRow({{.label = "load", .onClick = [this] {
                               if (stage != 3)
                                   return;
                               stage = 4;
                               timer = 0.0f;
                           },
                           .style = ui::ButtonStyle::Accent},
                          {.label = "exit", .onClick = [this] { closing = true; }}});
    loaderProgress = loader.addSection({.fullWidth = true, .framed = false}).addProgress({.label = "ready to load", .value = 1.0f, .showPercent = false});
}

void App::buildControls(ui::Window& window) {
    ui::Tab& controls = window.addTab("Controls");
    ui::Page& toggles = controls.addSubtab("Toggles", ui::Icon::Toggle);
    ui::Page& sliders = controls.addSubtab("Sliders", ui::Icon::Sliders);
    ui::Page& pickers = controls.addSubtab("Pickers", ui::Icon::Dropper);

    ui::Section& t = toggles.addSection({.title = "toggles", .column = 0});
    t.addToggle({.label = "big toggle", .value = true});
    t.addToggle({.label = "panic button", .value = true}).addKeybind({ImGuiKey_MouseX1, ui::BindMode::Toggle});
    t.addToggle({.label = "paint job", .value = true}).addColor({0.41f, 0.40f, 0.45f, 1.0f});
    auto greedy = t.addToggle({.label = "greedy toggle", .value = true});
    greedy.addColor({0.38f, 0.80f, 0.50f, 1.0f});
    greedy.addKeybind({ImGuiKey_F, ui::BindMode::Toggle});
    t.addToggle({.label = "locked (ask mandy)", .value = false, .enabled = false});
    t.addToggle({.label = "smol toggle", .value = false});
    t.addToggle({.label = "zoomies", .value = true});
    auto cog = t.addToggle({.label = "cog of wisdom", .value = true});
    cog.options().addSliderInt({.label = "wisdom", .value = 40, .min = 0, .max = 100, .format = "%d%%"});
    cog.options().addToggle({.label = "extra wise", .value = true});
    t.addToggle({.label = "what does this do", .value = true, .tooltip = "nobody knows. it has always been on."});
    t.addToggle({.label = "tail wag stepper", .value = true}).addStepper({.value = 3, .min = 0, .max = 9});

    ui::Section& b = toggles.addSection({.title = "buttons", .column = 0});
    auto booped = std::make_shared<int>(0);
    auto boopLabel = std::make_shared<ui::Label>();
    b.addButton({.label = "boop me", .onClick = [booped, boopLabel] {
                     ++*booped;
                     boopLabel->setText("booped " + std::to_string(*booped) + " times. why");
                 }});
    b.addButton({.label = "boop me harder", .onClick = [booped, boopLabel] {
                     *booped += 10;
                     boopLabel->setText("booped " + std::to_string(*booped) + " times. why");
                 },
                 .style = ui::ButtonStyle::Accent});
    b.addButton({.label = "can't boop me", .enabled = false});
    b.addButtonRow({{.label = "new"}, {.label = "rename"}});
    b.addButtonRow({{.label = "yes"}, {.label = "no"}, {.label = "mrrp"}});
    *boopLabel = b.addLabel({.text = "booped 0 times. why"});

    ui::Section& sweaty = toggles.addSection({.column = 0, .panes = {"sweaty", "cuddly"}});
    const ui::Color swatch = {0.41f, 0.40f, 0.45f, 1.0f};
    sweaty.pane(0).addToggle({.label = "box", .value = true}).addColor(swatch);
    sweaty.pane(0).addToggle({.label = "name", .value = true}).addColor(swatch);
    sweaty.pane(0).addToggle({.label = "health", .value = false}).addColor(swatch);
    sweaty.pane(0).addToggle({.label = "distance", .value = false}).addColor(swatch);
    sweaty.pane(1).addToggle({.label = "hugs", .value = true});

    ui::Section& morning = toggles.addSection({.column = 0, .panes = {"morning", "afternoon", "3am"}});
    morning.pane(0).addToggle({.label = "coffee", .value = true}).addColor(swatch);
    morning.pane(0).addToggle({.label = "toast", .value = false}).addColor(swatch);
    morning.pane(0).addToggle({.label = "headpats", .value = false}).addColor(swatch);
    morning.pane(0).addSliderInt({.label = "energy", .value = 70, .min = 0, .max = 100, .format = "%d%%"});

    ui::Section& k = toggles.addSection({.title = "toggles with kittens", .column = 1});
    auto parent = k.addToggle({.label = "parent toggle (hi uwu)", .value = true});
    parent.children().addSliderInt({.label = "kitten slider", .value = 25, .min = 0, .max = 100});
    parent.children().addDropdown({.label = "kitten dropdown", .items = {"first", "second", "third"}, .selected = 0});
    parent.children().addToggle({.label = "sub toggle", .value = true});
    auto grandparent = parent.children().addToggle({.label = "grandparent", .value = true});
    grandparent.children().addSliderFloat({.label = "grandkid slider", .value = 1.5f, .min = 0.0f, .max = 5.0f, .format = "%.1f"});
    auto great = grandparent.children().addToggle({.label = "great grandparent", .value = true});
    great.children().addSliderInt({.label = "ancient slider", .value = 3, .min = 0, .max = 9});
    great.children().addToggle({.label = "dust", .value = false});
    k.addToggle({.label = "a sibling, ignored", .value = false});
    k.addToggle({.label = "sleepy cat parent", .value = false}).children().addToggle({.label = "zzz", .value = true});
    k.addCollapsible({.label = "sock drawer"}).addToggle({.label = "left sock", .value = true});

    ui::Section& hk = toggles.addSection({.title = "hotkeys", .column = 1});
    hk.addKeybind({.label = "menu thing", .value = {ImGuiKey_None}});
    hk.addKeybind({.label = "mouse button four", .value = {ImGuiKey_MouseX1}});
    hk.addKeybind({.label = "mouse button five", .value = {ImGuiKey_MouseX2}});
    hk.addKeybind({.label = "the f key", .value = {ImGuiKey_F}});
    hk.addKeybind({.label = "caps lock (mrrp)", .value = {ImGuiKey_CapsLock}});
    hk.addKeybind({.label = "zoomies key", .value = {ImGuiKey_Space}});
    hk.addKeybind({.label = "delete everything", .value = {ImGuiKey_Delete}});
    hk.addKeybind({.label = "unbound, free", .value = {ImGuiKey_None}});
    hk.addToggle({.label = "hold to purr", .value = true}).addKeybind({ImGuiKey_V, ui::BindMode::Toggle});
    hk.addToggle({.label = "toggle to chill", .value = false}).addKeybind({ImGuiKey_C, ui::BindMode::Toggle});
    hk.addLabel({.text = "click a key, then press the new one. right click it for hold, toggle or always on. owo"});

    ui::Section& sf = toggles.addSection({.title = "scroll fade", .column = 1});
    for (int i = 1; i <= 18; ++i) {
        char label[32];
        std::snprintf(label, sizeof label, "keep scrolling %02d", i);
        sf.addToggle({.label = label, .value = i % 3 == 1});
    }
    sf.addLabel({.text = "the page fades at the edges while there is more to scroll to. it is very cool. look at it, nya"});

    ui::Section& whole = sliders.addSection({.title = "whole number sliders", .column = 0});
    whole.addSliderInt({.label = "tail wag speed", .value = 500, .min = 0, .max = 1000, .format = "%d rpm"});
    whole.addSliderInt({.label = "cringe level", .value = 70, .min = 0, .max = 100, .format = "%d%%", .style = ui::SliderStyle::Bar});
    whole.addSliderInt({.label = "ping tolerance", .value = 6, .min = 0, .max = 17, .format = "%dms", .showRange = true});
    whole.addSliderInt({.label = "treats owned", .value = 12, .min = 0, .max = 30, .valueBelow = true});
    whole.addSliderInt({.label = "left or right", .value = -20, .min = -50, .max = 50, .fillFromZero = true});
    whole.addSliderInt({.label = "wag, with buttons", .value = 0, .min = 0, .max = 1000, .format = "%d rpm", .buttons = true});
    whole.addSliderInt({.label = "cringe, with buttons", .value = 1, .min = 1, .max = 10, .style = ui::SliderStyle::Bar, .buttons = true});
    whole.addSliderInt({.label = "ping, with buttons", .value = 0, .min = 0, .max = 17, .format = "%dms", .buttons = true, .showRange = true});
    whole.addSliderInt({.label = "lean, with buttons", .value = -50, .min = -50, .max = 50, .buttons = true, .fillFromZero = true});
    whole.addLabel({.text = "whole numbers only. a range of 100 or more steps by 10 (sorry nya)."});

    ui::Section& wobbly = sliders.addSection({.title = "wobbly number sliders", .column = 1});
    wobbly.addSliderFloat({.label = "fov", .value = 4.04f, .min = 0.0f, .max = 30.0f, .format = "%.2fdeg"});
    wobbly.addSliderFloat({.label = "fluff opacity", .value = 37.0f, .min = 0.0f, .max = 100.0f, .format = "%.0f%%", .style = ui::SliderStyle::Bar});
    wobbly.addSliderFloat({.label = "microwave timer", .value = 0.5f, .min = 0.0f, .max = 2.0f, .format = "%.1fs", .showRange = true});
    wobbly.addSliderFloat({.label = "mystery number", .value = 0.39f, .min = 0.0f, .max = 1.0f, .valueBelow = true});
    wobbly.addSliderFloat({.label = "ear twitch", .value = -0.35f, .min = -1.0f, .max = 1.0f, .fillFromZero = true});
    wobbly.addSliderFloat({.label = "bar, with buttons", .value = 0.0f, .min = 0.0f, .max = 1.0f, .format = "%.1f", .style = ui::SliderStyle::Bar, .buttons = true});
    wobbly.addSliderFloat({.label = "under, with buttons", .value = 0.0f, .min = 0.0f, .max = 1.0f, .buttons = true, .valueBelow = true});
    wobbly.addSliderFloat({.label = "twitch, with buttons", .value = -1.0f, .min = -1.0f, .max = 1.0f, .buttons = true, .fillFromZero = true});
    wobbly.addLabel({.text = "click a number to type one. enter keeps it, escape runs away. owo"});

    ui::Section& nap = sliders.addSection({.title = "nap time sliders", .column = 0});
    nap.addSliderInt({.label = "sleepy kitty slider", .value = 30, .min = 0, .max = 100, .format = "%d%%", .style = ui::SliderStyle::Bar, .enabled = false});
    nap.addSliderFloat({.label = "loaf slider", .value = 0.5f, .min = 0.0f, .max = 1.0f, .valueBelow = true, .enabled = false});
    nap.addSliderInt({.label = "on break", .value = 5, .min = 0, .max = 10, .buttons = true, .showRange = true, .enabled = false});
    nap.addLabel({.text = "these are disabled. they are napping. mrrp."});

    ui::Section& zoo = sliders.addSection({.title = "slider zoo", .column = 1});
    zoo.addSliderInt({.label = "tiny slider", .value = 2, .min = 0, .max = 5, .style = ui::SliderStyle::Bar});
    zoo.addSliderInt({.label = "chonky slider", .value = 640, .min = 0, .max = 1024, .buttons = true});
    zoo.addSliderInt({.label = "meow volume", .value = 55, .min = 0, .max = 100, .format = "%d%%", .valueBelow = true});
    zoo.addSliderFloat({.label = "gravity (lol)", .value = 9.8f, .min = 0.0f, .max = 20.0f, .format = "%.1fm/s"});
    zoo.addSliderInt({.label = "temperature", .value = -4, .min = -30, .max = 40, .format = "%d deg", .fillFromZero = true});
    zoo.addSliderFloat({.label = "loading bar", .value = 99.0f, .min = 0.0f, .max = 100.0f, .format = "%.0f%%"});

    ui::Section& dd = pickers.addSection({.title = "dropdowns", .column = 0});
    dd.addDropdown({.label = "dropdown of destiny", .items = {"option a", "option b", "option c"}, .selected = 0});
    dd.addMultiDropdown({.label = "what's for dinner", .items = {"pizza", "tacos", "soup", "cereal", "noodles"}, .selected = {0, 1, 2, 3, 4}});
    dd.addDropdown({.label = "pick a day", .items = {"monday", "tuesday", "wednesday"}, .selected = 2});
    dd.addDropdown({.label = "closed for lunch", .items = {"option a", "option b"}, .selected = 1, .enabled = false});
    dd.addMultiDropdown({.label = "also closed", .items = {"pizza", "tacos"}, .selected = {0, 1}, .enabled = false});

    ui::Section& paw = pickers.addSection({.title = "paw palette", .column = 0});
    paw.addColor({.label = "sky", .value = {0.45f, 0.58f, 0.85f, 1.0f}});
    paw.addColor({.label = "grass", .value = {0.36f, 0.68f, 0.40f, 1.0f}});
    paw.addColor({.label = "sunburn", .value = {0.82f, 0.33f, 0.36f, 1.0f}});
    paw.addColor({.label = "grape soda", .value = {0.52f, 0.30f, 0.75f, 1.0f}});
    paw.addColor({.label = "toe beans", .value = {0.78f, 0.60f, 0.33f, 1.0f}});
    paw.addColor({.label = "mint", .value = {0.50f, 0.88f, 0.70f, 1.0f}});
    paw.addColor({.label = "blush", .value = {0.40f, 0.30f, 0.55f, 1.0f}});
    paw.addColor({.label = "ghost", .value = {0.75f, 0.75f, 0.80f, 0.55f}});

    ui::Section& longList = pickers.addSection({.title = "the long list", .column = 0});
    std::vector<ui::ListItem> things;
    const char* adjectives[] = {"sleepy", "angry", "fluffy", "wobbly", "suspicious", "tiny"};
    const char* nouns[] = {"kitten", "toaster", "sock", "bun", "lamp"};
    const int order[] = {0, 1, 2, 3, 4, 0, 2, 3};
    for (int i = 0; i < 30; ++i)
        things.push_back({std::string(adjectives[i % 6]) + " " + nouns[i < 8 ? order[i] : i % 5] + " " + std::to_string(i + 1), ""});
    longList.addList({.items = things, .selected = 0, .visibleRows = 8, .searchable = true, .placeholder = "search 30 things nya...", .summary = "%d of %d things"});

    ui::Section& colours = pickers.addSection({.title = "colours", .column = 1});
    colours.addColor({.label = "colour one", .value = {0.41f, 0.40f, 0.44f, 1.0f}});
    colours.addColor({.label = "colour two (nicer)", .value = {0.30f, 0.72f, 0.45f, 1.0f}});
    auto two = colours.addToggle({.label = "two colours", .value = true});
    two.addColor({0.92f, 0.92f, 0.92f, 1.0f});
    two.addColor({0.55f, 0.56f, 0.60f, 1.0f});
    auto three = colours.addToggle({.label = "three colours, why", .value = false});
    three.addColor({0.90f, 0.36f, 0.42f, 1.0f});
    three.addColor({0.90f, 0.80f, 0.33f, 1.0f});
    three.addColor({0.35f, 0.66f, 0.90f, 1.0f});
    colours.addColor({.label = "colour (nap time)", .value = {0.45f, 0.35f, 0.55f, 1.0f}, .enabled = false});
    colours.addLabel({.text = "right click a swatch to copy, paste or clear it."});

    ui::Section& texts = pickers.addSection({.title = "text and lists", .column = 1});
    texts.addTextInput({.label = "your name", .value = userName()});
    texts.addTextInput({.label = "notes", .value = "asdfghjkl uwu mrrp"});
    texts.addTextInput({.placeholder = "find something nya...", .icon = ui::Icon::Search});
    texts.addTextInput({.value = "120"});
    texts.addTextInput({.label = "locked field", .value = "e", .enabled = false});
    texts.addList({.items = {{"first entry", "DEFAULT"}, {"second entry", ""}, {"third entry", "NEW"}, {"this one is new :3", ""}, {"fifth entry", ""}}, .selected = 0, .visibleRows = 4});
}

void App::buildOtherTabs(ui::Window& window) {
    ui::Tab& visuals = window.addTab("Visuals");
    ui::Page& player = visuals.addSubtab("Player", ui::Icon::User);
    visuals.addSubtab("World", ui::Icon::Globe).addSection("environment").addSliderFloat({.label = "time of day", .value = 12.0f, .min = 0.0f, .max = 24.0f, .format = "%.1fh"});
    visuals.addSubtab("Local", ui::Icon::Eye).addSection("camera").addSliderInt({.label = "field of view", .value = 90, .min = 60, .max = 120, .format = "%d deg"});
    const ui::Color white{1.0f, 1.0f, 1.0f, 1.0f};
    EspPreview& p = preview;
    ui::Section& esp = player.addSection({.title = "ESP", .column = 0});
    esp.addCanvas({.height = 170.0f, .draw = [this](const ui::Canvas& canvas) { preview.draw(canvas); }, .interactive = true, .tooltipTitle = "Drag to turn the model, right drag to roll it.", .tooltip = "Wheel to zoom, double click to reset."});
    p.box = esp.addToggle({.label = "box", .value = true});
    p.boxColour = p.box.options().addColor({.label = "colour", .value = white});
    p.boxCorners = p.box.options().addToggle({.label = "corners only", .value = false});
    p.boxFilled = p.box.options().addToggle({.label = "filled", .value = false});
    p.name = esp.addToggle({.label = "name", .value = true});
    p.nameColour = p.name.options().addColor({.label = "colour", .value = white});
    p.healthBar = esp.addToggle({.label = "health bar", .value = true});
    p.barColour = p.healthBar.options().addColor({.label = "colour", .value = white});
    p.barByHealth = p.healthBar.options().addToggle({.label = "colour by health", .value = false});
    p.healthNumber = esp.addToggle({.label = "health number", .value = true});
    p.numberColour = p.healthNumber.options().addColor({.label = "colour", .value = white});
    p.tags = esp.addToggle({.label = "tags", .value = true});
    p.tagColour = p.tags.options().addColor({.label = "colour", .value = white});
    p.tagList = p.tags.options().addMultiDropdown({.label = "which ones", .items = {"Scoped", "Armor", "Reloading", "Flashed", "Defusing"}, .selected = {0, 1, 2}});
    p.health = esp.addSliderInt({.label = "fake health", .value = 87, .min = 0, .max = 100});
    p.glow = esp.addToggle({.label = "glow-up (uwu)", .value = true});
    p.paint = p.glow.children().addDropdown({.label = "paint type", .items = {"flat", "gradient", "shaded"}, .selected = 0});
    p.paintColour = p.glow.children().addColor({.label = "paint", .value = {0.93f, 0.93f, 0.93f, 1.0f}});
    p.seeThrough = p.glow.children().addSliderInt({.label = "see-through", .value = 100, .min = 0, .max = 100, .format = "%d%%"});
    p.peekaboo = p.glow.children().addToggle({.label = "peekaboo", .value = false});

    ui::Section& guest = player.addSection({.title = "the guest list", .column = 1});
    guest.addToggle({.label = "team one", .value = true});
    guest.addToggle({.label = "team two", .value = false});
    guest.addSliderInt({.label = "how far", .value = 250, .min = 0, .max = 500, .format = "%dm"});
    guest.addMultiDropdown({.label = "on the guest list", .items = {"the sweats", "the copers", "the bots", "everyone else"}, .selected = {0, 1}});
    ui::Section& looks = player.addSection({.title = "looks", .column = 1});
    looks.addToggle({.label = "fade when far", .value = true});
    looks.addSliderInt({.label = "fade amount", .value = 40, .min = 0, .max = 100, .format = "%d%%"});
    looks.addDropdown({.label = "text size", .items = {"small", "normal", "big"}, .selected = 1});

    ui::Tab& music = window.addTab("Music");
    music.addSubtab("Player", ui::Icon::Music).addSection("now playing").addLabel({.text = "nothing is playing."});
    music.addSubtab("Visualizer", ui::Icon::Bars).addSection("visualizer").addLabel({.text = "play something to see it wiggle."});
    music.addSubtab("Lyrics", ui::Icon::Quote).addSection("lyrics").addLabel({.text = "no lyrics found, sing it yourself nya"});
    music.addSubtab("Source", ui::Icon::Plug).addSection("source").addDropdown({.label = "listen to", .items = {"system audio", "spotify", "youtube music"}, .selected = 0});

    ui::Tab& players = window.addTab("Players");
    ui::Section& people = players.addSection({.title = "players", .column = 0});
    people.addList({.items = {}, .selected = 0, .visibleRows = 10, .searchable = true, .placeholder = "find someone nya..."});
    ui::Section& dossier = players.addSection({.title = "the dossier", .column = 1});
    dossier.addImage({.texture = noiseTexture(48, 48, 7, 0xFFFFFF), .size = {62.0f, 62.0f}, .title = "nobody selected", .rows = {{"team", "-"}, {"ping", "-"}}});

    ui::Tab& scripts = window.addTab("Scripts");
    scripts.addSection("Scripts").addButtonRow({{.label = "Load"}, {.label = "Reload"}, {.label = "Unload"}});
}

void App::buildSettings(ui::Window& window) {
    ui::Tab& settings = window.addTab("Settings");
    settingsTab = &settings;
    ui::Page& menuPage = settings.addSubtab("Menu", ui::Icon::Monitor);
    ui::Page& layoutPage = settings.addSubtab("Layout", ui::Icon::Grid);
    ui::Page& configPage = settings.addSubtab("Configs", ui::Icon::Save);

    ui::Section& face = menuPage.addSection({.title = "interface", .column = 0});
    s.menuKey = face.addKeybind({.label = "menu key", .value = {ImGuiKey_Insert}});
    s.scale = face.addDropdown({.label = "interface scale", .items = {"auto", "100%", "125%", "150%", "175%", "200%"}, .selected = 0});
    s.animations = face.addToggle({.label = "animations", .value = true});
    s.animationSpeed = face.addSliderFloat({.label = "animation speed", .value = 1.0f, .min = 0.25f, .max = 3.0f, .format = "%.2fx"});

    ui::Section& misc = menuPage.addSection({.title = "misc", .column = 0});
    s.tooltips = misc.addToggle({.label = "show tooltips", .value = true});
    s.confirm = misc.addToggle({.label = "confirm scary buttons", .value = true});
    s.saveOnExit = misc.addToggle({.label = "save on exit", .value = false});
    s.saveOnExit.addKeybind({ImGuiKey_F5, ui::BindMode::Toggle});
    misc.addToggle({.label = "rainbow mode (no)", .value = false, .enabled = false});
    s.onStartup = misc.addDropdown({.label = "on startup", .items = {"menu", "last page", "nothing"}, .selected = 0});
    s.autosave = misc.addSliderInt({.label = "autosave every", .value = 5, .min = 1, .max = 60, .format = "%d min", .showRange = true});
    s.zoomies = misc.addSliderFloat({.label = "cursor zoomies", .value = 1.0f, .min = 0.25f, .max = 2.75f, .format = "%.2fx", .valueBelow = true});
    s.tabPresses = misc.addSliderInt({.label = "tab key presses", .value = 0, .min = 0, .max = 999, .style = ui::SliderStyle::Bar, .buttons = true});

    ui::Section& notes = menuPage.addSection({.title = "notifications", .column = 0});
    s.notifications = notes.addToggle({.label = "notifications", .value = true});
    s.staysFor = notes.addSliderFloat({.label = "stays for", .value = 3.5f, .min = 1.0f, .max = 10.0f, .format = "%.1fs", .style = ui::SliderStyle::Bar});
    s.which = notes.addMultiDropdown({.label = "which ones", .items = {"whatever", "hotkeys", "configs", "widgets", "music"}, .selected = {0, 1, 2, 3, 4}});
    notes.addLabel({.text = "try them"});
    notes.addButtonRow({{.label = "ping", .onClick = [this] { toast(0, "", "hello? is this thing on. mrrp"); }},
                        {.label = "big ping", .onClick = [this] { toast(0, "Blossom", "config woaded ^w^. you are now 14% cooler"); }},
                        {.label = "essay ping", .onClick = [this] { toast(0, "a very long message", "this notification keeps going and going because someone typed a lot and nobody stopped them, mrrp, and now it wraps onto the next line like a sentence that forgot where it was going"); }}});
    notes.addButton({.label = "reset position", .onClick = [this] { library.resetNotificationAnchor(); }});
    notes.addLabel({.text = "drag the handle to put the notifications somewhere. the nearest edge picks the direction."});

    ui::Section& overlays = menuPage.addSection({.title = "overlays", .column = 1});
    s.watermark = overlays.addToggle({.label = "watermark", .value = true});
    s.watermarkOpacity = s.watermark.options().addSliderInt({.label = "opacity", .value = 100, .min = 10, .max = 100, .format = "%d%%"});
    s.showFps = s.watermark.options().addToggle({.label = "show fps", .value = true});
    s.showTime = s.watermark.options().addToggle({.label = "show the time", .value = true});
    s.watermark.options().addButton({.label = "reset position", .onClick = [this] { library.watermark().position = {-1.0f, -1.0f}; }});
    s.hotkeys = overlays.addToggle({.label = "hotkey list", .value = true});
    s.hotkeysOpacity = s.hotkeys.options().addSliderInt({.label = "opacity", .value = 100, .min = 10, .max = 100, .format = "%d%%"});
    s.hotkeys.options().addButton({.label = "reset position", .onClick = [this] { keybinds->resetPosition(); }});
    s.gallery = overlays.addToggle({.label = "peanut gallery", .value = true});
    s.galleryOpacity = s.gallery.options().addSliderInt({.label = "opacity", .value = 100, .min = 10, .max = 100, .format = "%d%%"});
    s.gallery.options().addButton({.label = "reset position", .onClick = [this] { spectators->resetPosition(); }});
    overlays.addLabel({.text = "drag an overlay to move it. works with the menu closed too."});
    overlays.addButton({.label = "reset overlay positions", .onClick = [this] {
                            library.watermark().position = {-1.0f, -1.0f};
                            keybinds->resetPosition();
                            spectators->resetPosition();
                            toast(3, "", "overlays went home");
                        }});

    ui::Section& sounds = menuPage.addSection({.title = "sounds", .column = 1});
    sounds.addToggle({.label = "click sounds", .value = true});
    sounds.addDropdown({.label = "sound pack", .items = {"quiet clicks", "loud clicks", "bubbles"}, .selected = 0});
    sounds.addSliderInt({.label = "master volume", .value = 60, .min = 0, .max = 100, .format = "%d%%", .style = ui::SliderStyle::Bar});
    sounds.addSliderInt({.label = "click volume", .value = 40, .min = 0, .max = 100, .format = "%d%%"});
    sounds.addSliderInt({.label = "toast volume", .value = 25, .min = 0, .max = 100, .format = "%d%%"});
    sounds.addSliderInt({.label = "meow volume", .value = 100, .min = 0, .max = 100, .format = "%d%%", .valueBelow = true});
    sounds.addLabel({.text = "none of these make a sound. use your imagination. mrrp."});

    ui::Section& win = menuPage.addSection({.title = "window", .column = 1});
    s.topmost = win.addToggle({.label = "stay on top", .value = false});
    s.snap = win.addToggle({.label = "snap to edges", .value = true});
    s.magnetism = win.addDropdown({.label = "edge magnetism", .items = {"barely", "a bit", "a lot"}, .selected = 1});
    s.opacity = win.addSliderInt({.label = "menu opacity", .value = 100, .min = 20, .max = 100, .format = "%d%%"});
    s.wiggle = win.addToggle({.label = "title bar wiggle", .value = true});
    win.addButton({.label = "put the window back", .onClick = [this] { menu->recenter(); }});

    ui::Section& look = menuPage.addSection({.title = "theme", .column = 1});
    s.preset = look.addDropdown({.label = "preset", .items = {"Blossom", "Classic", "Midnight", "Mint"}, .selected = 0});
    s.preset.onChange([this](const int& index) { applyPreset(index); });
    s.themeName = look.addInputRow({.value = "my_blossom_theme", .placeholder = "theme name"},
                                   {{.label = "load", .onClick = [this] {
                                         const std::string name = trim(s.themeName.get());
                                         if (!name.empty() && library.loadConfig("themes/" + name))
                                             toast(2, "", "theme " + name + " loaded");
                                         else
                                             toast(2, "", "no theme called " + name);
                                     }},
                                    {.label = "save", .onClick = [this] {
                                         const std::string name = trim(s.themeName.get());
                                         if (!name.empty() && library.saveConfig("themes/" + name, themePrefix()))
                                             toast(2, "", "theme " + name + " saved");
                                         else
                                             toast(2, "", "that theme name won't work");
                                     }},
                                    {.label = "reset", .onClick = [this] {
                                         library.resetConfig(themePrefix());
                                         toast(2, "", "theme reset");
                                     }}});
    const ui::Theme defaults;
    const Preset& blossom = presets[0];
    s.tree = look.addTree({.items = {{.label = "window", .children = {{.label = "Window", .color = blossom.window}, {.label = "Page", .color = blossom.page}, {.label = "Panel", .color = blossom.panel}, {.label = "Well", .color = blossom.well}, {.label = "Popup", .color = blossom.panel}}, .open = true},
                                     {.label = "lines", .children = {{.label = "Edge", .color = defaults.frameEdge}, {.label = "Line", .color = defaults.frameLine}, {.label = "Outline", .color = defaults.outline}}},
                                     {.label = "text", .children = {{.label = "Text", .color = defaults.text}, {.label = "Dim", .color = defaults.textDim}, {.label = "Disabled", .color = defaults.textDisabled}, {.label = "Buttons", .color = defaults.buttonText}}},
                                     {.label = "accent", .children = {{.label = "Accent", .color = blossom.accent}}},
                                     {.label = "controls", .children = {{.label = "Control", .color = defaults.control}, {.label = "Field", .color = defaults.field}}}},
                           .visibleRows = 9});
    s.shimmer = look.addToggle({.label = "shimmer (fancy)", .value = true});
    s.shimmerSpeed = s.shimmer.children().addSliderFloat({.label = "shimmer speed", .value = 1.0f, .min = 0.0f, .max = 3.0f, .format = "%.2fx"});
    s.grid = look.addToggle({.label = "background grid", .value = true});
    s.gridStrength = s.grid.children().addSliderInt({.label = "grid strength", .value = 100, .min = 0, .max = 100, .format = "%d%%"});
    s.gradient = look.addToggle({.label = "panel gradient", .value = true});
    s.gradientDepth = s.gradient.children().addSliderInt({.label = "gradient depth", .value = 100, .min = 0, .max = 200, .format = "%d%%"});
    s.outline = look.addSliderInt({.label = "outline strength", .value = 100, .min = 0, .max = 100, .format = "%d%%"});
    s.rowContrast = look.addSliderInt({.label = "row contrast", .value = 4, .min = 0, .max = 16});
    s.titleWave = look.addToggle({.label = "title wave (silly)", .value = true});
    ui::Group& metrics = look.addCollapsible({.label = "metrics (sizes)"});
    s.edgeFade = metrics.addSliderInt({.label = "edge fade", .value = 10, .min = 0, .max = 30, .format = "%dpx"});
    s.tooltipDelay = metrics.addSliderFloat({.label = "tooltip delay", .value = 0.42f, .min = 0.0f, .max = 1.5f, .format = "%.2fs"});
    look.addLabel({.text = "colours change as you drag. themes live in configs\\themes, go look. nya."});

    ui::Section& grid = layoutPage.addSection({.title = "grid", .column = 0});
    s.columns = grid.addSliderInt({.label = "columns", .value = 2, .min = 1, .max = 4, .style = ui::SliderStyle::Bar, .buttons = true});
    s.gap = grid.addSliderInt({.label = "gap between sections", .value = 8, .min = 0, .max = 24, .format = "%dpx"});
    s.padding = grid.addSliderInt({.label = "padding inside sections", .value = 8, .min = 2, .max = 16, .format = "%dpx"});
    grid.addButtonRow({{.label = "undo the order", .onClick = [this] { menu->resetLayout(); }},
                       {.label = "undo it all", .onClick = [this] {
                            menu->resetLayout();
                            s.columns.reset();
                            s.gap.reset();
                            s.padding.reset();
                        }}});
    ui::Section& preview = layoutPage.addSection({.title = "tiny preview", .column = 1});
    preview.addLayoutPreview(menuPage, 64.0f);
    preview.addLabel({.text = "drag a section by its title to move it to another place or column. the ones below slide out of the way. the grid is saved with the config, so it remembers your crimes. nya"});

    ui::Section& configs = configPage.addSection({.title = "configs", .column = 0});
    s.configName = configs.addTextInput({.label = "name", .placeholder = "type a name here uwu"});
    s.configName.setPersistent(false);
    configs.addButtonRow({{.label = "new", .onClick = [this] {
                               const std::string typed = trim(s.configName.get());
                               const std::string name = typed.empty() ? freshName("config") : typed;
                               if (library.configExists(name)) {
                                   toast(2, "", "there's already a config called " + name);
                                   return;
                               }
                               if (!library.saveConfig(name)) {
                                   toast(2, "", "that name won't work as a file name");
                                   return;
                               }
                               meta.current = name;
                               saveMeta();
                               refreshConfigs(name);
                               s.configName.set("");
                               toast(2, "", "made " + name);
                           }},
                          {.label = "rename", .onClick = [this] {
                               const std::string from = selectedConfig();
                               const std::string to = trim(s.configName.get());
                               if (from.empty() || to.empty() || !library.renameConfig(from, to)) {
                                   toast(2, "", "type a new free name first");
                                   return;
                               }
                               if (meta.fallback == from)
                                   meta.fallback = to;
                               if (meta.current == from)
                                   meta.current = to;
                               std::replace(meta.shared.begin(), meta.shared.end(), from, to);
                               saveMeta();
                               refreshConfigs(to);
                               s.configName.set("");
                               toast(2, "", from + " is now " + to);
                           }}});
    s.configs = configs.addList({.items = {}, .selected = 0, .visibleRows = 7, .searchable = true, .placeholder = "find a config nya..."});
    s.configs.setPersistent(false);

    ui::Section& buttons = configPage.addSection({.title = "buttons", .column = 1});
    buttons.addButton({.label = "load it", .onClick = [this] {
                           const std::string name = selectedConfig();
                           if (!name.empty() && library.loadConfig(name)) {
                               meta.current = name;
                               saveMeta();
                               toast(2, "", "loaded " + name);
                           } else {
                               toast(2, "", "couldn't read " + name);
                               refreshConfigs();
                           }
                       }});
    buttons.addButton({.label = "save it", .onClick = [this] {
                           const std::string name = selectedConfig();
                           if (!name.empty() && library.saveConfig(name)) {
                               meta.current = name;
                               saveMeta();
                               refreshConfigs(name);
                               toast(2, "", "saved " + name);
                           }
                       }});
    buttons.addButton({.label = "paste from clipboard", .onClick = [this] {
                           const char* clip = ImGui::GetClipboardText();
                           if (!clip || !library.importConfig(clip)) {
                               toast(2, "", "the clipboard doesn't look like a config");
                               return;
                           }
                           const std::string name = freshName("shared");
                           library.saveConfig(name);
                           meta.shared.push_back(name);
                           meta.current = name;
                           saveMeta();
                           refreshConfigs(name);
                           toast(2, "", "pasted into " + name);
                       }});
    buttons.addButton({.label = "copy to clipboard", .onClick = [this] {
                           ImGui::SetClipboardText(library.exportConfig().c_str());
                           toast(2, "", "copied the current config");
                       }});
    buttons.addButton({.label = "make it the default", .onClick = [this] {
                           const std::string name = selectedConfig();
                           if (name.empty())
                               return;
                           meta.fallback = name;
                           saveMeta();
                           refreshConfigs(name);
                           toast(2, "", name + " loads on startup now");
                       }});
    buttons.addButton({.label = "delete (scary)", .onClick = [this] {
                           const std::string name = selectedConfig();
                           if (name.empty() || configNames.size() <= 1) {
                               toast(2, "", "keep at least one config");
                               return;
                           }
                           library.deleteConfig(name);
                           meta.shared.erase(std::remove(meta.shared.begin(), meta.shared.end(), name), meta.shared.end());
                           if (meta.fallback == name)
                               meta.fallback = "default";
                           if (meta.current == name)
                               meta.current = meta.fallback;
                           saveMeta();
                           refreshConfigs();
                           toast(2, "", "deleted " + name);
                       },
                       .scary = true});
}

void App::build() {
    buildCard();
    ui::Window& window = library.createWindow({.title = "Blossom", .id = "menu", .size = {640.0f, 600.0f}, .visible = false});
    menu = &window;
    buildControls(window);
    buildOtherTabs(window);
    settingsIndex = 5;
    buildSettings(window);

    RECT client{};
    GetClientRect(hwnd, &client);
    const float width = float(client.right - client.left);
    library.setWatermark({.title = "Blossom", .fields = {userName()}, .visible = false});
    keybinds = &library.createKeybindList({.title = "Keybinds", .position = {12.0f, 303.0f}, .width = 134.0f, .visible = false});
    spectators = &library.createPanel({.title = "Spectators", .position = {width - 146.0f, 67.0f}, .width = 134.0f, .visible = false});
    spectators->addRoster({});
}

void App::sync() {
    ui::Theme& th = library.theme();
    th.animations = s.animations.get();
    th.animationSpeed = s.animationSpeed.get();
    th.scrollSpeed = s.zoomies.get();
    th.shimmer = s.shimmer.get();
    th.shimmerSpeed = s.shimmerSpeed.get();
    th.grid = s.grid.get();
    th.gridStrength = float(s.gridStrength.get()) / 100.0f;
    th.panelGradient = s.gradient.get();
    th.gradientDepth = float(s.gradientDepth.get()) / 100.0f;
    th.rowContrast = s.rowContrast.get();
    th.titleWave = s.titleWave.get();
    th.edgeFade = float(s.edgeFade.get());
    th.tooltipDelay = s.tooltipDelay.get();
    th.sectionGap = float(s.gap.get());
    th.sectionPadding = float(s.padding.get());
    th.frameFill = s.tree.color("window/Window").get();
    th.page = s.tree.color("window/Page").get();
    const ui::Color panel = s.tree.color("window/Panel").get();
    th.panelTop = panel;
    th.panelBottom = {panel.r * 0.74f, panel.g * 0.78f, panel.b * 0.74f, 1.0f};
    th.well = s.tree.color("window/Well").get();
    th.popup = s.tree.color("window/Popup").get();
    th.frameEdge = s.tree.color("lines/Edge").get();
    th.frameLine = s.tree.color("lines/Line").get();
    const ui::Color outline = s.tree.color("lines/Outline").get();
    th.outline = {outline.r, outline.g, outline.b, float(s.outline.get()) / 100.0f};
    th.text = s.tree.color("text/Text").get();
    th.textDim = s.tree.color("text/Dim").get();
    th.textDisabled = s.tree.color("text/Disabled").get();
    th.buttonText = s.tree.color("text/Buttons").get();
    th.accent = s.tree.color("accent/Accent").get();
    th.control = s.tree.color("controls/Control").get();
    th.field = s.tree.color("controls/Field").get();

    library.setTooltips(s.tooltips.get());
    library.setConfirmScaryButtons(s.confirm.get());
    if (s.scale.get() != lastScale) {
        lastScale = s.scale.get();
        const float choices[] = {1.0f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f};
        float scale = choices[std::clamp(lastScale, 0, 5)];
        if (lastScale == 0)
            scale = std::round(ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd) * 4.0f) / 4.0f;
        library.setScale(scale);
    }

    const bool live = stage == 5;
    ui::WatermarkConfig& mark = library.watermark();
    mark.visible = live && s.watermark.get();
    mark.opacity = float(s.watermarkOpacity.get()) / 100.0f;
    if (user.empty())
        user = userName();
    mark.fields = {user};
    if (s.showFps.get()) {
        char fps[32];
        std::snprintf(fps, sizeof fps, "%d fps", int(ImGui::GetIO().Framerate + 0.5f));
        mark.fields.push_back(fps);
    }
    if (s.showTime.get()) {
        char clock[16];
        const std::time_t now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        std::strftime(clock, sizeof clock, "%H:%M", &local);
        mark.fields.push_back(clock);
    }
    keybinds->setVisible(live && s.hotkeys.get());
    keybinds->setOpacity(float(s.hotkeysOpacity.get()) / 100.0f);
    spectators->setVisible(live && s.gallery.get());
    spectators->setOpacity(float(s.galleryOpacity.get()) / 100.0f);

    menu->setOpacity(float(s.opacity.get()) / 100.0f);
    menu->setTopmost(s.topmost.get());
    const float pull[] = {4.0f, 10.0f, 24.0f};
    menu->setSnap(s.snap.get() ? pull[std::clamp(s.magnetism.get(), 0, 2)] : 0.0f);
    menu->setTitleWave(s.wiggle.get());
    menu->setColumns(s.columns.get());
    library.setNotificationHandle(live && menu->visible() && menu->selectedTab().get() == settingsIndex && settingsTab->selectedSubtab().get() == 0);
    gameIcon.follow(th.accent);
}

void App::step(float dt) {
    timer += dt;
    if (stage == 0) {
        const float progress = std::min(timer / 2.4f, 1.0f);
        startupProgress.set(progress);
        startupProgress.setLabel(int(timer * 2.5f) % 2 == 0 ? "fetching modules.." : "fetching modules...");
        if (progress >= 1.0f && timer > 2.7f) {
            stage = 1;
            timer = 0.0f;
            card->selectedTab().set(1);
            card->setSize({280.0f, 0.0f});
        }
    } else if (stage == 1) {
        if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && !trim(license.get()).empty()) {
            stage = 2;
            timer = 0.0f;
            card->selectedTab().set(2);
            card->setSize({236.0f, 0.0f});
        }
    } else if (stage == 2) {
        const float progress = std::min(timer / 1.8f, 1.0f);
        signingProgress.set(progress);
        signingProgress.setLabel(progress < 0.5f ? "preparing" : "checking license");
        if (progress >= 1.0f && timer > 2.1f) {
            stage = 3;
            timer = 0.0f;
            card->selectedTab().set(3);
            card->setSize({372.0f, 0.0f});
        }
    } else if (stage == 4) {
        const float progress = std::min(timer / 2.2f, 1.0f);
        loaderProgress.set(progress);
        loaderProgress.setLabel(progress < 0.35f ? "preparing" : progress < 1.0f ? "loading.." : "done");
        if (timer > 2.8f) {
            stage = 5;
            timer = 0.0f;
            card->setVisible(false);
            const int startup = s.onStartup.get();
            if (startup == 0)
                menu->selectedTab().set(0);
            menu->setVisible(startup != 2);
            toast(3, "Blossom", startup == 2 ? "press your menu key to open the menu" : "welcome back, " + userName());
        }
    }
    if (stage < 5 && !card->visible()) {
        if (closing) {
            PostQuitMessage(0);
        } else {
            ShowWindow(hwnd, SW_MINIMIZE);
            card->setVisible(true);
        }
    }
    if (closing && stage < 5)
        PostQuitMessage(0);
    if (stage == 5) {
        const ui::Binding key = s.menuKey.get();
        if (key.key != ImGuiKey_None && ImGui::IsKeyPressed(key.key, false) && !ImGui::GetIO().WantTextInput)
            menu->setVisible(!menu->visible());
        if (ImGui::IsKeyPressed(ImGuiKey_Tab, false))
            s.tabPresses.set(std::min(s.tabPresses.get() + 1, 999));
        autosaveTimer += dt;
        if (autosaveTimer >= float(s.autosave.get()) * 60.0f) {
            autosaveTimer = 0.0f;
            if (library.saveConfig(meta.current))
                toast(2, "", "autosaved " + meta.current);
        }
    }
    refreshTimer += dt;
    const bool browsing = stage == 5 && menu->visible() && menu->selectedTab().get() == settingsIndex && settingsTab->selectedSubtab().get() == 2;
    if (browsing && (refreshTimer > 2.0f || !wasBrowsing)) {
        refreshTimer = 0.0f;
        refreshConfigs();
    }
    wasBrowsing = browsing;
}

}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    ImGui_ImplWin32_EnableDpiAwareness();
    WNDCLASSEXW cls{sizeof(cls), CS_CLASSDC, proc, 0, 0, instance, nullptr, LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr, L"Blossom", nullptr};
    RegisterClassExW(&cls);
    HWND hwnd = CreateWindowW(cls.lpszClassName, L"Blossom", WS_OVERLAPPEDWINDOW, 80, 60, 1440, 900, nullptr, nullptr, instance, nullptr);

    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount = 2;
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow = hwnd;
    desc.SampleDesc.Count = 1;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    D3D_FEATURE_LEVEL level;
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &desc, &chain, &device, &level, &context)))
        if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &desc, &chain, &device, &level, &context)))
            return 1;
    makeTarget();
    ShowWindow(hwnd, SW_SHOWMAXIMIZED);
    UpdateWindow(hwnd);

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(device, context);

    App app;
    app.hwnd = hwnd;
    const std::filesystem::path configDirectory = exeDirectory() / "configs";
    ui::LibraryConfig config;
    config.configDirectory = utf8(configDirectory);
    if (!app.library.initialize(config))
        return 2;
    app.metaFile = configDirectory / "blossom.meta";
    app.build();

    if (!app.library.configExists("default"))
        app.library.saveConfig("default");
    app.meta = readMeta(app.metaFile);
    if (!app.library.configExists(app.meta.fallback))
        app.meta.fallback = "default";
    app.library.loadConfig(app.meta.fallback);
    const Preset& classic = presets[1];
    if (app.s.tree.color("accent/Accent").get() == classic.accent && app.s.tree.color("window/Page").get() == classic.page && app.s.tree.color("window/Window").get() == classic.window) {
        app.s.preset.set(0);
        app.applyPreset(0);
    }
    app.meta.current = app.meta.fallback;
    app.saveMeta();
    app.refreshConfigs(app.meta.current);

    bool running = true;
    while (running) {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
            if (message.message == WM_QUIT)
                running = false;
        }
        if (!running)
            break;
        if (pendingWidth != 0 && pendingHeight != 0) {
            if (target)
                target->Release();
            target = nullptr;
            chain->ResizeBuffers(0, pendingWidth, pendingHeight, DXGI_FORMAT_UNKNOWN, 0);
            pendingWidth = pendingHeight = 0;
            makeTarget();
        }
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        app.step(io.DeltaTime);
        app.sync();
        app.library.render();
        ImGui::Render();
        const float clear[4] = {15.0f / 255.0f, 15.0f / 255.0f, 15.0f / 255.0f, 1.0f};
        context->OMSetRenderTargets(1, &target, nullptr);
        context->ClearRenderTargetView(target, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        chain->Present(1, 0);
    }

    if (app.stage == 5 && app.s.saveOnExit.get())
        app.library.saveConfig(app.meta.current);
    app.saveMeta();
    app.library.shutdown();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (target)
        target->Release();
    chain->Release();
    context->Release();
    device->Release();
    return 0;
}
