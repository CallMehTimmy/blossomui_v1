#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "imgui.h"

namespace ui {

struct Color {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    bool operator==(const Color&) const = default;
};

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

Color retint(const Color& designed, const Color& designedFor, const Color& accent);

enum class BindMode { Hold, Toggle, Always };

struct Binding {
    ImGuiKey key = ImGuiKey_None;
    BindMode mode = BindMode::Toggle;

    bool operator==(const Binding&) const = default;
};

enum class SliderStyle { Line, Bar };
enum class ButtonStyle { Normal, Accent };
enum class Corner { TopLeft, TopCenter, TopRight, BottomLeft, BottomCenter, BottomRight };

enum class Icon {
    None,
    Toggle,
    Sliders,
    Dropper,
    User,
    Globe,
    Eye,
    Music,
    Bars,
    Quote,
    Plug,
    Monitor,
    Grid,
    Save,
    Gear,
    Info,
    Search,
    ChevronDown,
    ChevronRight,
    Caret,
    CaretUp,
    Person,
    PersonSmall,
    Folder,
    FolderOpen,
    Pencil
};

namespace detail {

struct Flags {
    bool enabled = true;
    bool visible = true;
    bool persistent = true;
    std::string label;
};

template <class T>
struct State : Flags {
    T value{};
    T initial{};
    std::vector<std::function<void(const T&)>> listeners;
    bool notifying = false;

    void assign(const T& next) {
        if (value == next)
            return;
        value = next;
        if (notifying)
            return;
        notifying = true;
        for (std::size_t i = 0; i < listeners.size(); ++i) {
            const T snapshot = value;
            listeners[i](snapshot);
        }
        notifying = false;
    }
};

struct Frame;
struct Node;
struct GroupData;
struct SectionData;
struct PageData;
struct TabData;
struct WindowData;
struct LibraryData;

}

class Item {
public:
    Item() = default;
    explicit Item(std::shared_ptr<detail::Flags> flags) : flags_(std::move(flags)) {}

    void setEnabled(bool enabled) const { flags_->enabled = enabled; }
    void setVisible(bool visible) const { flags_->visible = visible; }
    void setLabel(std::string label) const { flags_->label = std::move(label); }
    void setPersistent(bool persistent) const { flags_->persistent = persistent; }
    bool enabled() const { return flags_->enabled; }
    bool visible() const { return flags_->visible; }
    const std::string& label() const { return flags_->label; }

private:
    std::shared_ptr<detail::Flags> flags_;
};

template <class T>
class Value {
public:
    Value() = default;
    explicit Value(std::shared_ptr<detail::State<T>> state) : state_(std::move(state)) {}

    const T& get() const { return state_->value; }
    void set(const T& value) const { state_->assign(value); }
    void reset() const { state_->assign(state_->initial); }
    void onChange(std::function<void(const T&)> callback) const { state_->listeners.push_back(std::move(callback)); }
    void setEnabled(bool enabled) const { state_->enabled = enabled; }
    void setVisible(bool visible) const { state_->visible = visible; }
    void setLabel(std::string label) const { state_->label = std::move(label); }
    void setPersistent(bool persistent) const { state_->persistent = persistent; }
    bool enabled() const { return state_->enabled; }
    bool visible() const { return state_->visible; }
    const std::string& label() const { return state_->label; }

private:
    std::shared_ptr<detail::State<T>> state_;
};

struct ToggleConfig {
    std::string label;
    bool value = false;
    std::string tooltip;
    bool enabled = true;
};

struct StepperConfig {
    std::string label;
    int value = 0;
    int min = 0;
    int max = 10;
    int step = 1;
    bool enabled = true;
};

struct SliderIntConfig {
    std::string label;
    int value = 0;
    int min = 0;
    int max = 100;
    std::string format = "%d";
    SliderStyle style = SliderStyle::Line;
    bool buttons = false;
    bool showRange = false;
    bool valueBelow = false;
    bool fillFromZero = false;
    bool enabled = true;
};

struct SliderFloatConfig {
    std::string label;
    float value = 0.0f;
    float min = 0.0f;
    float max = 1.0f;
    float step = 0.0f;
    std::string format = "%.2f";
    SliderStyle style = SliderStyle::Line;
    bool buttons = false;
    bool showRange = false;
    bool valueBelow = false;
    bool fillFromZero = false;
    bool enabled = true;
};

struct ProgressConfig {
    std::string label;
    float value = 0.0f;
    bool showPercent = true;
};

struct DropdownConfig {
    std::string label;
    std::vector<std::string> items;
    int selected = 0;
    bool enabled = true;
};

struct MultiDropdownConfig {
    std::string label;
    std::vector<std::string> items;
    std::vector<int> selected;
    bool enabled = true;
};

struct ColorConfig {
    std::string label;
    Color value;
    bool enabled = true;
};

struct KeybindConfig {
    std::string label;
    Binding value;
    bool enabled = true;
};

struct TextInputConfig {
    std::string label;
    std::string value;
    std::string placeholder;
    Icon icon = Icon::None;
    bool password = false;
    bool enabled = true;
};

struct ListItem {
    std::string text;
    std::string tag;
    ImTextureID image = ImTextureID{};
};

struct ListConfig {
    std::vector<ListItem> items;
    int selected = 0;
    int visibleRows = 8;
    float rowHeight = 14.0f;
    bool searchable = false;
    bool framed = true;
    std::string placeholder;
    std::string summary;
    bool enabled = true;
};

struct TreeItem {
    std::string label;
    Color color;
    std::vector<TreeItem> children;
    bool open = false;
};

struct TreeConfig {
    std::vector<TreeItem> items;
    int visibleRows = 8;
};

struct ButtonConfig {
    std::string label;
    std::function<void()> onClick;
    ButtonStyle style = ButtonStyle::Normal;
    bool enabled = true;
    bool scary = false;
};

struct LabelConfig {
    std::string text;
    std::string value;
    bool dim = true;
    bool bold = false;
    bool compact = false;
    bool valueDim = false;
};

struct HeadingConfig {
    Icon icon = Icon::Person;
    std::string title;
    std::string subtitle;
};

struct CollapsibleConfig {
    std::string label;
    bool open = false;
};

struct ImageConfig {
    ImTextureID texture = ImTextureID{};
    Vec2 size = {48.0f, 48.0f};
    std::string title;
    std::vector<std::pair<std::string, std::string>> rows;
};

struct CanvasInput {
    bool hovered = false;
    bool dragging = false;
    bool rightDragging = false;
    Vec2 delta;
    float wheel = 0.0f;
    bool doubleClicked = false;
};

class Canvas {
public:
    Canvas(const detail::Frame* frame, ImVec2 topLeft, ImVec2 bottomRight, CanvasInput input) : frame_(frame), topLeft_(topLeft), bottomRight_(bottomRight), input_(input) {}

    ImDrawList* drawList() const;
    ImVec2 topLeft() const { return topLeft_; }
    ImVec2 bottomRight() const { return bottomRight_; }
    float scale() const;
    const CanvasInput& input() const { return input_; }
    void text(ImVec2 pos, const Color& color, const std::string& text, bool bold = false) const;
    float textWidth(const std::string& text, bool bold = false) const;

private:
    const detail::Frame* frame_;
    ImVec2 topLeft_;
    ImVec2 bottomRight_;
    CanvasInput input_;
};

struct CanvasConfig {
    float height = 120.0f;
    std::function<void(const Canvas&)> draw;
    bool interactive = false;
    std::string tooltipTitle;
    std::string tooltip;
};

struct SectionConfig {
    std::string title;
    int column = -1;
    bool fullWidth = false;
    bool framed = true;
    std::vector<std::string> panes;
};

class Group;

class Page;

class Keybind : public Value<Binding> {
public:
    Keybind() = default;
    Keybind(std::shared_ptr<detail::State<Binding>> state, std::shared_ptr<bool> active) : Value<Binding>(std::move(state)), active_(std::move(active)) {}

    bool active() const { return *active_; }

private:
    std::shared_ptr<bool> active_;
};

class Toggle : public Value<bool> {
public:
    Toggle() = default;
    Toggle(std::shared_ptr<detail::State<bool>> state, std::shared_ptr<detail::Node> node) : Value<bool>(std::move(state)), node_(std::move(node)) {}

    Keybind addKeybind(Binding binding = {}) const;
    Value<Color> addColor(Color color) const;
    Value<int> addStepper(StepperConfig config) const;
    Group& children() const;
    Group& options() const;

private:
    std::shared_ptr<detail::Node> node_;
};

class List : public Value<int> {
public:
    List() = default;
    List(std::shared_ptr<detail::State<int>> state, std::shared_ptr<detail::Node> node) : Value<int>(std::move(state)), node_(std::move(node)) {}

    void setItems(std::vector<ListItem> items) const;
    const std::vector<ListItem>& items() const;

private:
    std::shared_ptr<detail::Node> node_;
};

class Tree {
public:
    Tree() = default;
    explicit Tree(std::shared_ptr<detail::Node> node) : node_(std::move(node)) {}

    Value<Color> color(const std::string& path) const;
    std::vector<std::string> paths() const;

private:
    std::shared_ptr<detail::Node> node_;
};

class Roster : public Item {
public:
    Roster() = default;
    Roster(std::shared_ptr<detail::Flags> flags, std::shared_ptr<detail::Node> node) : Item(std::move(flags)), node_(std::move(node)) {}

    void setNames(std::vector<std::string> names) const;

private:
    std::shared_ptr<detail::Node> node_;
};

class Label : public Item {
public:
    Label() = default;
    Label(std::shared_ptr<detail::Flags> flags, std::shared_ptr<detail::Node> node) : Item(std::move(flags)), node_(std::move(node)) {}

    void setText(std::string text) const;
    void setValue(std::string value) const;

private:
    std::shared_ptr<detail::Node> node_;
};

class Group {
public:
    explicit Group(std::shared_ptr<detail::GroupData> data);

    Toggle addToggle(ToggleConfig config);
    Value<int> addStepper(StepperConfig config);
    Value<int> addSliderInt(SliderIntConfig config);
    Value<float> addSliderFloat(SliderFloatConfig config);
    Value<float> addProgress(ProgressConfig config);
    Value<int> addDropdown(DropdownConfig config);
    Value<std::vector<int>> addMultiDropdown(MultiDropdownConfig config);
    Value<Color> addColor(ColorConfig config);
    Keybind addKeybind(KeybindConfig config);
    Value<std::string> addTextInput(TextInputConfig config);
    List addList(ListConfig config);
    Item addButton(ButtonConfig config);
    std::vector<Item> addButtonRow(std::vector<ButtonConfig> buttons);
    Label addLabel(LabelConfig config);
    Item addHeading(HeadingConfig config);
    Item addImage(ImageConfig config);
    Item addCanvas(CanvasConfig config);
    Item addSeparator(bool accent = false);
    Tree addTree(TreeConfig config);
    Item addLayoutPreview(Page& page, float height = 64.0f);
    Value<std::string> addInputRow(TextInputConfig input, std::vector<ButtonConfig> buttons);
    Roster addRoster(std::vector<std::string> names);
    Item addSpacing(float height);
    Group& addCollapsible(CollapsibleConfig config);

protected:
    std::shared_ptr<detail::GroupData> data_;
};

class Section : public Group {
public:
    explicit Section(std::shared_ptr<detail::SectionData> data);

    Group& pane(int index);
    Value<int> selectedPane() const;
    void setTitle(std::string title);
    void setVisible(bool visible);

private:
    std::shared_ptr<detail::SectionData> section_;
};

class Page {
public:
    explicit Page(std::shared_ptr<detail::PageData> data);

    Section& addSection(SectionConfig config);
    Section& addSection(std::string title);
    void resetLayout();

private:
    friend class Group;
    std::shared_ptr<detail::PageData> data_;
};

class Tab {
public:
    explicit Tab(std::shared_ptr<detail::TabData> data);

    Page& addSubtab(std::string label, Icon icon = Icon::None);
    Section& addSection(SectionConfig config);
    Section& addSection(std::string title);
    Value<int> selectedSubtab() const;
    void setLabel(std::string label);

private:
    std::shared_ptr<detail::TabData> data_;
};

struct WindowConfig {
    std::string title = "window";
    std::string id;
    std::string footerTitle;
    std::string footerText;
    ImTextureID footerImage = ImTextureID{};
    Vec2 size = {640.0f, 600.0f};
    Vec2 position = {-1.0f, -1.0f};
    Vec2 minSize = {420.0f, 320.0f};
    Vec2 maxSize = {4096.0f, 4096.0f};
    int columns = 2;
    std::vector<float> columnWeights;
    int selectedTab = 0;
    float opacity = 1.0f;
    bool visible = true;
    bool draggable = true;
    bool resizable = true;
    bool autoHeight = false;
    bool titleWave = true;
    bool controls = false;
    bool animated = true;
    bool topmost = false;
    bool tabStrip = true;
    float snap = 0.0f;
};

class Window {
public:
    explicit Window(std::shared_ptr<detail::WindowData> data);

    Tab& addTab(std::string label);
    Section& addSection(SectionConfig config);
    Section& addSection(std::string title);
    Value<int> selectedTab() const;

    void setTitle(std::string title);
    void setFooter(std::string title, std::string text, ImTextureID image = ImTextureID{});
    void setVisible(bool visible);
    void setAccentColor(Color color);
    void setOpacity(float opacity);
    void setSize(Vec2 size);
    void setPosition(Vec2 position);
    void setColumns(int columns);
    void setDraggable(bool draggable);
    void setResizable(bool resizable);
    void setTitleWave(bool wave);
    void setTopmost(bool topmost);
    void setSnap(float distance);
    void recenter();
    void resetLayout();
    void onClose(std::function<void()> callback);

    bool visible() const;
    Vec2 size() const;
    Vec2 position() const;

private:
    std::shared_ptr<detail::WindowData> data_;
};

struct PanelConfig {
    std::string title;
    Vec2 position = {16.0f, 16.0f};
    float width = 150.0f;
    bool visible = true;
    bool draggable = true;
};

class Panel : public Group {
public:
    explicit Panel(std::shared_ptr<detail::WindowData> data);

    void setTitle(std::string title);
    void setVisible(bool visible);
    void setPosition(Vec2 position);
    void setOpacity(float opacity);
    void resetPosition();
    bool visible() const;

private:
    std::shared_ptr<detail::WindowData> window_;
};

struct WatermarkConfig {
    std::string title;
    std::vector<std::string> fields;
    Corner corner = Corner::TopRight;
    Icon icon = Icon::Person;
    bool visible = true;
    Vec2 position = {-1.0f, -1.0f};
    float opacity = 1.0f;
    bool draggable = true;
};

struct Notification {
    std::string title;
    std::string text;
    float duration = 3.5f;
    Icon icon = Icon::PersonSmall;
};

struct Theme {
    Color accent = {0.878f, 0.431f, 0.239f, 1.0f};
    Color text = {0.902f, 0.902f, 0.902f, 1.0f};
    Color textDim = {0.553f, 0.553f, 0.553f, 1.0f};
    Color textDisabled = {0.345f, 0.345f, 0.345f, 1.0f};
    Color buttonText = {0.769f, 0.765f, 0.769f, 1.0f};
    Color frameEdge = {0.475f, 0.475f, 0.475f, 1.0f};
    Color frameLine = {0.208f, 0.208f, 0.208f, 1.0f};
    Color frameFill = {0.114f, 0.114f, 0.114f, 1.0f};
    Color page = {0.067f, 0.067f, 0.067f, 1.0f};
    Color panelTop = {0.090f, 0.086f, 0.090f, 1.0f};
    Color panelBottom = {0.067f, 0.067f, 0.067f, 1.0f};
    Color well = {0.047f, 0.043f, 0.051f, 1.0f};
    Color control = {0.129f, 0.110f, 0.122f, 1.0f};
    Color field = {0.098f, 0.098f, 0.098f, 1.0f};
    Color outline = {0.0f, 0.0f, 0.0f, 1.0f};
    Color popup = {0.090f, 0.086f, 0.090f, 1.0f};
    float sectionGap = 8.0f;
    float sectionPadding = 8.0f;
    float animationSpeed = 1.0f;
    float shimmerSpeed = 1.0f;
    float gridStrength = 1.0f;
    float gradientDepth = 1.0f;
    float scrollSpeed = 1.0f;
    float edgeFade = 10.0f;
    float tooltipDelay = 0.42f;
    int rowContrast = 4;
    bool animations = true;
    bool shimmer = true;
    bool grid = true;
    bool panelGradient = true;
    bool titleWave = true;
};

struct Fonts {
    ImFont* regular = nullptr;
    ImFont* bold = nullptr;
};

struct LibraryConfig {
    Fonts fonts;
    std::string fontDirectory;
    std::string configDirectory = "configs";
    float scale = 1.0f;
    Corner notificationCorner = Corner::BottomRight;
    Theme theme;
};

class Library {
public:
    Library();
    ~Library();
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;

    bool initialize(LibraryConfig config = {});
    void shutdown();
    bool initialized() const;

    Window& createWindow(WindowConfig config = {});
    Panel& createPanel(PanelConfig config = {});
    Panel& createKeybindList(PanelConfig config = {});
    void setWatermark(WatermarkConfig config);
    WatermarkConfig& watermark();
    void notify(Notification notification);
    void setNotificationHandle(bool visible);
    void resetNotificationAnchor();
    void setTooltips(bool enabled);
    void setConfirmScaryButtons(bool enabled);

    Theme& theme();
    const Fonts& fonts() const;
    void setScale(float scale);
    float scale() const;
    void render();

    std::string exportConfig(const std::string& filter = {}) const;
    bool importConfig(const std::string& text);
    void resetConfig(const std::string& filter = {});
    bool saveConfig(const std::string& name, const std::string& filter = {}) const;
    bool loadConfig(const std::string& name);
    bool checkConfig(const std::string& name) const;
    bool configExists(const std::string& name) const;
    bool deleteConfig(const std::string& name) const;
    bool renameConfig(const std::string& from, const std::string& to) const;
    std::vector<std::string> listConfigs(const std::string& folder = {}) const;
    std::string configDirectory() const;

private:
    std::shared_ptr<detail::LibraryData> data_;
};

}
