/*
    The part of Visage (external/visage) that Griddy's frames use, drawn with juce::Graphics instead of the GPU: the page needs no
    bgfx and no WebGL. Sizes, edges and text positions follow Visage's shapes and font.cpp. JuceVisageBridge paints the frames.
*/

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <string>
#include <vector>

namespace visage
{
struct EmbeddedFile
{
    const char* name;
};

namespace fonts
{
    extern ::visage::EmbeddedFile Lato_Regular_ttf;
}

struct Point
{
    float x = 0.0f, y = 0.0f;
    Point operator- (Point other) const { return { x - other.x, y - other.y }; }
};

enum class MouseCursor { Arrow, IBeam, Pointing, Crosshair, Dragging, HorizontalResize, VerticalResize };
enum MouseButton { kMouseButtonNone = 0, kMouseButtonLeft = 1, kMouseButtonMiddle = 2, kMouseButtonRight = 4 };
enum Modifiers { kModifierNone = 0, kModifierCmd = 1, kModifierRegCtrl = 2, kModifierMacCtrl = 4, kModifierAlt = 8, kModifierShift = 16 };
enum class KeyCode { Unknown = 0, A = 'a', C = 'c', V = 'v', X = 'x', Z = 'z' };

struct KeyEvent
{
    KeyEvent (KeyCode key, int mods, bool isDown) : key_code (key), modifiers (mods), key_down (isDown) {}
    KeyCode key_code;
    int modifiers;
    bool key_down;
};

struct MouseEvent
{
    Point position, window_position;
    MouseButton button_id = kMouseButtonNone;
    int button_state = 0, modifiers = 0, repeat_click_count = 0;
    float wheel_delta_x = 0.0f, wheel_delta_y = 0.0f, precise_wheel_delta_x = 0.0f, precise_wheel_delta_y = 0.0f;
    bool wheel_momentum = false;
};

struct Font
{
    enum Justification { kCenter = 0, kLeft = 1, kRight = 2 };
    Font (float fontSize, const EmbeddedFile&) : size (fontSize) {}
    float size;
};

//==============================================================================
/** Draws one frame. The Graphics' origin is the frame's corner. */
class Canvas
{
public:
    Canvas (juce::Graphics& graphics, float frameWidth, float frameHeight) : g (graphics), w (frameWidth), h (frameHeight) {}

    float width() const { return w; }
    float height() const { return h; }

    void setColor (unsigned int argb) { g.setColour (juce::Colour (argb)); }

    void fill (float x, float y, float fillWidth, float fillHeight) { g.fillRect (x, y, fillWidth, fillHeight); }
    void circle (float x, float y, float diameter) { g.fillEllipse (x, y, diameter, diameter); }
    void ring (float x, float y, float diameter, float thickness)
    {
        g.drawEllipse (juce::Rectangle<float> (x, y, diameter, diameter).reduced (thickness * 0.5f), thickness);
    }

    void roundedRectangle (float x, float y, float rectWidth, float rectHeight, float rounding)
    {
        g.fillRoundedRectangle (x, y, rectWidth, rectHeight, rounding);
    }

    void roundedRectangleBorder (float x, float y, float rectWidth, float rectHeight, float rounding, float thickness)
    {
        g.drawRoundedRectangle (juce::Rectangle<float> (x, y, rectWidth, rectHeight).reduced (thickness * 0.5f),
                                rounding - thickness * 0.5f, thickness);
    }

    void segment (float x1, float y1, float x2, float y2, float thickness, bool) { g.drawLine (x1, y1, x2, y2, thickness); }

    void triangle (float x1, float y1, float x2, float y2, float x3, float y3)
    {
        juce::Path path;
        path.addTriangle (x1, y1, x2, y2, x3, y3);
        g.fillPath (path);
    }

    /** The middle of the arc, 0 is to the right, and how far it goes to each side, in radians. */
    void roundedArc (float x, float y, float diameter, float thickness, float centre, float length);

    void text (const juce::String& string, const Font&, Font::Justification, float x, float y, float textWidth, float textHeight);
    void text (const std::string& string, const Font& font, Font::Justification justification, float x, float y, float textWidth, float textHeight)
    {
        text (juce::String::fromUTF8 (string.data(), (int) string.size()), font, justification, x, y, textWidth, textHeight);
    }
    void text (const char* string, const Font& font, Font::Justification justification, float x, float y, float textWidth, float textHeight)
    {
        text (juce::String::fromUTF8 (string), font, justification, x, y, textWidth, textHeight);
    }

private:
    juce::Graphics& g;
    float w, h;
};

//==============================================================================
class Frame;

struct FrameEventHandler
{
    std::function<void (Frame*)> request_redraw, request_keyboard_focus;
    std::function<void (MouseCursor)> set_cursor_style;
    std::function<std::string()> read_clipboard_text;
    std::function<void (const std::string&)> set_clipboard_text;
};

class Frame
{
public:
    struct DrawCallbacks
    {
        void operator+= (std::function<void (Canvas&)> callback) { list.push_back (std::move (callback)); }
        std::vector<std::function<void (Canvas&)>> list;
    };

    Frame() = default;
    explicit Frame (const std::string&) {}
    virtual ~Frame() = default;

    virtual void draw (Canvas&) {}
    virtual void mouseEnter (const MouseEvent&) {}
    virtual void mouseExit (const MouseEvent&) {}
    virtual void mouseDown (const MouseEvent&) {}
    virtual void mouseUp (const MouseEvent&) {}
    virtual void mouseMove (const MouseEvent&) {}
    virtual void mouseDrag (const MouseEvent&) {}
    virtual bool mouseWheel (const MouseEvent&) { return false; }
    virtual bool keyPress (const KeyEvent&) { return false; }

    DrawCallbacks& onDraw() { return drawCallbacks; }

    float x() const { return left; }
    float y() const { return top; }
    float width() const { return w; }
    float height() const { return h; }
    Frame* parent() const { return parentFrame; }

    void setBounds (float newX, float newY, float newWidth, float newHeight)
    {
        redraw();
        left = newX;
        top = newY;
        w = newWidth;
        h = newHeight;
        redraw();
    }

    bool isVisible() const { return visible; }
    void setVisible (bool shouldBeVisible)
    {
        if (visible == shouldBeVisible)
            return;

        visible = true;
        redraw();
        visible = shouldBeVisible;
    }

    void addChild (Frame* child)
    {
        children.push_back (child);
        child->parentFrame = this;
        child->setEventHandler (handler);
    }
    void removeAllChildren() { children.clear(); }

    void setEventHandler (FrameEventHandler* newHandler)
    {
        handler = newHandler;
        for (auto* child : children)
            child->setEventHandler (newHandler);
    }

    void redraw()
    {
        if (visible && handler != nullptr)
            handler->request_redraw (this);
    }

    void setCursorStyle (MouseCursor cursor)
    {
        if (handler != nullptr)
            handler->set_cursor_style (cursor);
    }

    /** The topmost visible frame there, in this frame's coordinates. */
    Frame* frameAtPoint (Point point)
    {
        for (auto child = children.rbegin(); child != children.rend(); ++child)
        {
            const auto inside = point - Point { (*child)->left, (*child)->top };
            if ((*child)->visible && inside.x >= 0.0f && inside.y >= 0.0f && inside.x < (*child)->w && inside.y < (*child)->h)
                return (*child)->frameAtPoint (inside);
        }
        return this;
    }

    /** Draws the frame and its children, the first at the back. */
    void paint (juce::Graphics&);

private:
    DrawCallbacks drawCallbacks;
    std::vector<Frame*> children;
    Frame* parentFrame = nullptr;
    FrameEventHandler* handler = nullptr;
    float left = 0.0f, top = 0.0f, w = 0.0f, h = 0.0f;
    bool visible = true;
};

/** The bridge never opens it here. */
class ApplicationWindow
{
};
} // namespace visage
