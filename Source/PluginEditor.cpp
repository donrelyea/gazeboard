#include "PluginEditor.h"
#include "Dsp/Presets.h"
#include "WindowPlacement.h"

#include <algorithm>

namespace gb
{
namespace
{

juce::Colour ink() { return juce::Colour (0xfff4e7cf); }

constexpr int kEditorW = 1480;
constexpr int kEditorH = 940;
constexpr int kMinW = 1180;
constexpr int kMinH = 740;
constexpr int kMaxW = 2400;
constexpr int kMaxH = 1500;
constexpr double kAspect = 1480.0 / 940.0;

struct Style
{
    juce::Colour body;
    juce::Colour accent;
    juce::Colour text;
    bool light = false;
};

Style styleFor (int type)
{
    switch (type)
    {
        case Squeeze: return { juce::Colour (0xffd5dbe3), juce::Colour (0xff8fd0ff), juce::Colour (0xff1b1e24), true };
        case Lift: return { juce::Colour (0xffe0b12e), juce::Colour (0xfffff1b0), juce::Colour (0xff2a2208), true };
        case Muffin: return { juce::Colour (0xff6a4aa0), juce::Colour (0xffe6d4ff), juce::Colour (0xfff7f1ff), false };
        case Bender: return { juce::Colour (0xffc44728), juce::Colour (0xffffc7a8), juce::Colour (0xfffff4ee), false };
        case Rodent: return { juce::Colour (0xffd26522), juce::Colour (0xffffe0b0), juce::Colour (0xff2a1408), true };
        case Screamer: return { juce::Colour (0xff2f8f45), juce::Colour (0xffd8ffb0), juce::Colour (0xfff3fff4), false };
        case Companion: return { juce::Colour (0xffc6a25a), juce::Colour (0xff5a3a18), juce::Colour (0xff2a2010), true };
        case Dive: return { juce::Colour (0xffb11f2c), juce::Colour (0xffffe08a), juce::Colour (0xfffff6f4), false };
        case Detune: return { juce::Colour (0xff7e93aa), juce::Colour (0xffd5ecff), juce::Colour (0xff101820), true };
        case Glide: return { juce::Colour (0xffe4d0b2), juce::Colour (0xff8a5a32), juce::Colour (0xff2c2418), true };
        case Ensemble: return { juce::Colour (0xff2f62b5), juce::Colour (0xffc9ddff), juce::Colour (0xfff4f7ff), false };
        case Dimension: return { juce::Colour (0xff171717), juce::Colour (0xffd4b15a), juce::Colour (0xfff6e7bf), false };
        case Jet: return { juce::Colour (0xffc43774), juce::Colour (0xffffd0e4), juce::Colour (0xfffff5f9), false };
        case Phase: return { juce::Colour (0xffe0782c), juce::Colour (0xff3a2414), juce::Colour (0xff2a160c), true };
        case Wobble: return { juce::Colour (0xff6c8a38), juce::Colour (0xffe7f5c4), juce::Colour (0xfff7ffe8), false };
        case PanTrem: return { juce::Colour (0xff98a2ac), juce::Colour (0xfff2f6ff), juce::Colour (0xff1a1e24), true };
        case Digital: return { juce::Colour (0xff1c6848), juce::Colour (0xffb6ffd8), juce::Colour (0xfff2fff8), false };
        case Tape: return { juce::Colour (0xff8a5730), juce::Colour (0xffffe1c2), juce::Colour (0xfffff8f0), false };
        case ReverseRoom: return { juce::Colour (0xff243c8c), juce::Colour (0xffd5e2ff), juce::Colour (0xfff5f8ff), false };
        case GatedReverse: return { juce::Colour (0xff3a2d86), juce::Colour (0xffe0d6ff), juce::Colour (0xfff7f4ff), false };
        case Bloom: return { juce::Colour (0xff2b8c88), juce::Colour (0xffd8fff8), juce::Colour (0xfff4fffd), false };
        case DarkVast: return { juce::Colour (0xff14131a), juce::Colour (0xff9a7adf), juce::Colour (0xfff0e9ff), false };
        case SoftFocus: return { juce::Colour (0xffd7a3b6), juce::Colour (0xff6a3044), juce::Colour (0xff3a2030), true };
        case Stack: return { juce::Colour (0xff161616), juce::Colour (0xfff2f2f2), juce::Colour (0xfff4f4f4), false };
        case Combo: return { juce::Colour (0xff6e3c24), juce::Colour (0xffffd7a8), juce::Colour (0xfffff6ec), false };
        case Graphic: return { juce::Colour (0xff3e434a), juce::Colour (0xfff0c14a), juce::Colour (0xfff6f7f8), false };
        default: return { juce::Colour (0xff2a2428), juce::Colour (0xff8a8088), juce::Colour (0xffd9d0d4), false };
    }
}

juce::String slotParam (int slot, const char* field)
{
    return "s" + juce::String (slot + 1) + "_" + field;
}

juce::String knobParam (int slot, int knob)
{
    return "s" + juce::String (slot + 1) + "_k" + juce::String (knob + 1);
}

juce::String safePresetName (juce::String name)
{
    name = name.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ._-");
    name = name.trim();
    if (name.isEmpty())
        name = "Board";
    return name.substring (0, 64);
}

void drawScrews (juce::Graphics& g, juce::Rectangle<float> b)
{
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    for (auto p : { b.getTopLeft(), b.getTopRight(), b.getBottomLeft(), b.getBottomRight() })
    {
        const auto c = p + juce::Point<float> (p.x < b.getCentreX() ? 10.f : -10.f, p.y < b.getCentreY() ? 10.f : -10.f);
        g.fillEllipse (c.x - 3.5f, c.y - 3.5f, 7.f, 7.f);
        g.setColour (juce::Colour (0xffc8c2b8));
        g.drawLine (c.x - 2.2f, c.y, c.x + 2.2f, c.y, 1.f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
    }
}

} // namespace

class Editor::BoardLook : public juce::LookAndFeel_V4
{
public:
    BoardLook()
    {
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1a1216));
        setColour (juce::ComboBox::textColourId, ink());
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xffc4a574));
        setColour (juce::ComboBox::arrowColourId, juce::Colour (0xffc4a574));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff24181c));
        setColour (juce::PopupMenu::textColourId, ink());
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff6a3a48));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff1a1216));
        setColour (juce::TextEditor::textColourId, ink());
        setColour (juce::TextEditor::outlineColourId, juce::Colour (0xffc4a574));
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a242c));
        setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff8d3a4a));
        setColour (juce::TextButton::textColourOffId, ink());
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1c140f));
        setColour (juce::TooltipWindow::textColourId, ink());
        setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xffc4a574));
        setColour (juce::Label::textColourId, ink());
    }
};

class Editor::Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob (juce::RangedAudioParameter& parameter, float resetValue, juce::String title, bool fader = false)
        : param (parameter),
          reset (resetValue),
          title (std::move (title)),
          fader (fader),
          attachment (parameter, [this] (float v) { shown = v; refreshTip(); repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    void setTitle (juce::String t)
    {
        title = std::move (t);
        refreshTip();
        repaint();
    }

    void setReset (float value) { reset = value; }
    void setHelp (juce::String text) { help = std::move (text); refreshTip(); }

    void paint (juce::Graphics& g) override
    {
        g.reduceClipRegion (getLocalBounds());
        auto b = getLocalBounds().toFloat();
        const float norm = param.convertTo0to1 (shown);
        if (fader)
        {
            auto slot = b.reduced (b.getWidth() * 0.36f, 16.f);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillRoundedRectangle (slot, 3.f);
            const float y = juce::jmap (norm, slot.getBottom() - 8.f, slot.getY() + 4.f);
            g.setColour (juce::Colour (0xfff0c14a));
            g.fillRoundedRectangle (slot.getX() - 3.f, y - 4.f, slot.getWidth() + 6.f, 8.f, 2.f);
            g.setColour (ink());
            g.setFont (juce::FontOptions (10.f));
            g.drawFittedText (title, getLocalBounds().removeFromBottom (14), juce::Justification::centred, 1);
            return;
        }

        const float side = juce::jmin (b.getWidth(), b.getHeight() - 16.f);
        auto dial = juce::Rectangle<float> (side, side).withCentre ({ b.getCentreX(), b.getCentreY() - 6.f });
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (dial.translated (0.f, 2.f));
        g.setColour (juce::Colour (0xff2a2e34));
        g.fillEllipse (dial);
        g.setColour (juce::Colour (0xff8e949c));
        g.drawEllipse (dial.reduced (2.f), 3.f);
        g.setColour (juce::Colour (0xff1a1c20));
        g.fillEllipse (dial.reduced (7.f));
        const float ang = juce::jmap (norm, -2.35f, 2.35f);
        juce::Path pointer;
        pointer.addRoundedRectangle (-1.5f, -dial.getWidth() * 0.34f, 3.f, dial.getWidth() * 0.28f, 1.f);
        g.setColour (juce::Colour (0xfff4efe4));
        g.fillPath (pointer, juce::AffineTransform::rotation (ang).translated (dial.getCentreX(), dial.getCentreY()));
        g.setColour (ink().withAlpha (0.92f));
        g.setFont (juce::FontOptions (11.f));
        g.drawFittedText (title, getLocalBounds().removeFromBottom (14), juce::Justification::centred, 1);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        anchor = param.getValue();
        attachment.beginGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const bool fine = e.mods.isShiftDown() || e.mods.isCtrlDown() || e.mods.isCommandDown() || e.mods.isAltDown();
        const float sens = (fine ? 0.0011f : 0.0062f) * (fader ? 1.f : 1.f);
        const float next = juce::jlimit (0.f, 1.f, anchor - e.getDistanceFromDragStartY() * sens);
        attachment.setValueAsPartOfGesture (param.convertFrom0to1 (next));
    }

    void mouseUp (const juce::MouseEvent&) override { attachment.endGesture(); }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        attachment.setValueAsCompleteGesture (reset);
    }

private:
    void refreshTip()
    {
        juce::String tip = title + ": " + param.getText (param.convertTo0to1 (shown), 16);
        const auto unit = param.getLabel();
        if (unit.isNotEmpty())
            tip << " " << unit;
        tip << ". Drag up or down. Shift, Ctrl, or Command is fine adjust. Double-click resets.";
        if (help.isNotEmpty())
            tip << " " << help;
        setTooltip (tip);
    }

    juce::RangedAudioParameter& param;
    float reset = 0.f;
    float shown = 0.f;
    float anchor = 0.f;
    juce::String title;
    juce::String help;
    bool fader = false;
    juce::ParameterAttachment attachment;
};

class Editor::Pedal : public juce::Component
{
public:
    Pedal (Editor& owner, int slotIn)
        : editor (owner), slot (slotIn)
    {
        rebuild();
    }

    int slotIndex() const { return slot; }

    juce::Point<float> jackInParent (bool input) const
    {
        const float x = input ? (float) getX() + 7.f : (float) getRight() - 7.f;
        const float y = (float) getY() + (float) getHeight() * 0.78f;
        return { x, y };
    }

    void rebuild()
    {
        knobs.clear();
        foot = nullptr;
        const auto state = editor.processor.currentState();
        type = (int) std::lround (state.slot[slot].type);
        if (type < 0 || type >= TypeCount)
            type = Empty;
        auto& apvts = editor.processor.apvts;
        const int count = knobCount (type);
        for (int k = 0; k < count; ++k)
        {
            if (auto* raw = apvts.getParameter (knobParam (slot, k)))
            {
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (raw))
                {
                    const auto& info = knobInfo (type, k);
                    juce::String title = info.name != nullptr ? info.name : "Knob";
                    if (type == Graphic)
                    {
                        title = title.replace (" Hz", "").replace (" kHz", "k").replace ("Level", "Out");
                    }
                    auto knob = std::make_unique<Knob> (*ranged, info.def, title, type == Graphic);
                    knob->setHelp (info.tip != nullptr ? info.tip : "");
                    addAndMakeVisible (*knob);
                    knobs.push_back (std::move (knob));
                }
            }
        }
        foot = std::make_unique<Foot> (*this);
        addAndMakeVisible (*foot);
        close = std::make_unique<Close> (*this);
        addAndMakeVisible (*close);
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto style = styleFor (type);
        auto b = getLocalBounds().toFloat().reduced (4.f, 3.f);
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        g.fillRoundedRectangle (b.translated (0.f, 4.f), 10.f);
        juce::ColourGradient grad (style.body.brighter (0.16f), b.getTopLeft(), style.body.darker (0.28f), b.getBottomLeft(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (b, 10.f);
        if (type == Stack || type == Combo)
        {
            g.setColour (style.text.withAlpha (0.18f));
            for (float y = b.getY() + 78.f; y < b.getBottom() - 78.f; y += 5.f)
                g.drawLine (b.getX() + 14.f, y, b.getRight() - 14.f, y, 1.f);
        }
        g.setColour (style.accent.withAlpha (0.9f));
        g.fillRoundedRectangle (b.getX() + 10.f, b.getY() + 34.f, b.getWidth() - 20.f, 4.f, 2.f);
        g.setColour (style.body.brighter (0.35f));
        g.drawRoundedRectangle (b, 10.f, 1.5f);
        drawScrews (g, b);
        g.setColour (style.light ? juce::Colours::black.withAlpha (0.12f) : juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (b.getX() + 12.f, b.getY() + 8.f, b.getWidth() - 24.f, 22.f, 4.f);
        g.setColour (style.text);
        g.setFont (juce::FontOptions (13.f).withStyle ("Bold"));
        const juce::String label = type == Empty ? "ADD" : typeName (type);
        g.drawFittedText (label, juce::Rectangle<int> ((int) b.getX(), (int) b.getY() + 8, (int) b.getWidth(), 22), juce::Justification::centred, 1);

        const bool engaged = foot != nullptr && foot->engaged();
        auto led = juce::Rectangle<float> (12.f, 12.f).withCentre ({ b.getCentreX(), b.getBottom() - 78.f });
        if (engaged)
        {
            g.setColour (style.accent.withAlpha (0.35f));
            g.fillEllipse (led.expanded (5.f));
            g.setColour (style.accent.brighter (0.4f));
        }
        else
        {
            g.setColour (juce::Colours::black.withAlpha (0.55f));
        }
        g.fillEllipse (led);
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillEllipse (b.getX() + 2.f, b.getCentreY() + 18.f, 10.f, 10.f);
        g.fillEllipse (b.getRight() - 12.f, b.getCentreY() + 18.f, 10.f, 10.f);

        if (type == Empty)
        {
            g.setColour (style.text.withAlpha (0.8f));
            g.setFont (juce::FontOptions (28.f));
            g.drawFittedText ("+", getLocalBounds().reduced (20, 70), juce::Justification::centred, 1);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12, 8);
        area.removeFromTop (30);
        auto bottom = area.removeFromBottom (72);
        if (foot != nullptr)
            foot->setBounds (bottom.withSizeKeepingCentre (46, 46));
        if (close != nullptr)
            close->setBounds (getWidth() - 24, 6, 16, 16);
        if (knobs.empty())
            return;
        if (type == Graphic)
        {
            auto row = area.reduced (2, 8);
            const int w = juce::jmax (8, row.getWidth() / (int) knobs.size());
            for (size_t i = 0; i < knobs.size(); ++i)
                knobs[i]->setBounds (row.getX() + (int) i * w, row.getY(), w, row.getHeight());
            return;
        }
        const int cols = knobs.size() > 4 ? 4 : juce::jmax (1, (int) knobs.size());
        const int rows = (int) ((knobs.size() + (size_t) cols - 1) / (size_t) cols);
        const int cellW = area.getWidth() / cols;
        const int cellH = area.getHeight() / juce::jmax (1, rows);
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            const int c = (int) i % cols;
            const int r = (int) i / cols;
            knobs[i]->setBounds (area.getX() + c * cellW, area.getY() + r * cellH, cellW, cellH);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != this)
            return;
        if (e.mods.isPopupMenu())
        {
            showMenu();
            return;
        }
        if (e.y < 36)
        {
            dragging = true;
            anchor = getPosition();
            editor.dragSlot = slot;
        }
        else if (type == Empty)
        {
            openTypes();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging || e.eventComponent != this)
            return;
        if (editor.wallOn())
            return;
        setTopLeftPosition (anchor + juce::Point<int> (e.getDistanceFromDragStartX(), e.getDistanceFromDragStartY()));
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;
        const bool click = e.getDistanceFromDragStart() < 6.f;
        dragging = false;
        editor.dragSlot = -1;
        if (click)
            openTypes();
        else
            editor.finishDrag (slot);
        editor.relayout();
    }

    void openTypes()
    {
        juce::PopupMenu menu;
        for (int t = 0; t < TypeCount; ++t)
            menu.addItem (t + 1, typeName (t), true, t == type);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int result)
        {
            if (result > 0)
                editor.assignType (slot, result - 1);
        });
    }

    void showMenu()
    {
        juce::PopupMenu menu;
        menu.addItem (1, "Change pedal");
        menu.addItem (2, "Remove");
        menu.addItem (3, "Swap with next");
        menu.addSeparator();
        menu.addItem (4, "Series");
        menu.addItem (5, "Path A");
        menu.addItem (6, "Path B");
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int result)
        {
            if (result == 1)
                openTypes();
            else if (result == 2)
                editor.assignType (slot, Empty);
            else if (result == 3)
                editor.swapWithNext (slot);
            else if (result >= 4 && result <= 6)
                editor.assignPath (slot, result - 4);
        });
    }

    void toggleBypass()
    {
        auto& apvts = editor.processor.apvts;
        if (auto* p = apvts.getParameter (slotParam (slot, "bypass")))
        {
            const float next = p->getValue() >= 0.5f ? 0.f : 1.f;
            p->beginChangeGesture();
            p->setValueNotifyingHost (next);
            p->endChangeGesture();
        }
        repaint();
    }

private:
    class Foot : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Foot (Pedal& owner)
            : pedal (owner),
              attachment (*dynamic_cast<juce::RangedAudioParameter*> (owner.editor.processor.apvts.getParameter (slotParam (owner.slot, "bypass"))),
                          [this] (float) { repaint(); pedal.repaint(); }, nullptr)
        {
            attachment.sendInitialUpdate();
            setTooltip ("Footswitch. Click to bypass this pedal. The LED is lit when the pedal is on.");
        }
        bool engaged() const
        {
            if (auto* p = pedal.editor.processor.apvts.getRawParameterValue (slotParam (pedal.slot, "bypass")))
                return p->load() < 0.5f;
            return false;
        }
        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat().reduced (2.f);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillEllipse (b.translated (0.f, 2.f));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f2f2), b.getCentreX(), b.getY(),
                                                     juce::Colour (0xff8d9298), b.getCentreX(), b.getBottom(), false));
            g.fillEllipse (b);
            g.setColour (juce::Colour (0xff5c6168));
            g.fillEllipse (b.reduced (b.getWidth() * 0.28f));
        }
        void mouseUp (const juce::MouseEvent&) override { pedal.toggleBypass(); }
        Pedal& pedal;
        juce::ParameterAttachment attachment;
    };

    class Close : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Close (Pedal& owner) : pedal (owner)
        {
            setTooltip ("Remove this pedal from the slot.");
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillEllipse (getLocalBounds().toFloat());
            g.setColour (ink());
            g.drawLine (4, 4, (float) getWidth() - 4, (float) getHeight() - 4, 1.4f);
            g.drawLine ((float) getWidth() - 4, 4, 4, (float) getHeight() - 4, 1.4f);
        }
        void mouseUp (const juce::MouseEvent&) override
        {
            auto& ed = pedal.editor;
            const int index = pedal.slot;
            juce::MessageManager::callAsync ([&ed, index] { ed.assignType (index, Empty); });
        }
        Pedal& pedal;
    };

    Editor& editor;
    int slot = 0;
    int type = Empty;
    bool dragging = false;
    juce::Point<int> anchor;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::unique_ptr<Foot> foot;
    std::unique_ptr<Close> close;
};

Editor::Editor (Processor& p)
    : juce::AudioProcessorEditor (p),
      processor (p),
      look (std::make_unique<BoardLook>()),
      tips (this, 480)
{
    setLookAndFeel (look.get());
    setResizable (true, true);
    setResizeLimits (kMinW, kMinH, kMaxW, kMaxH);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (kAspect);

    for (auto* button : { &prev, &next, &save, &rename, &remove, &import, &exportBtn, &wall, &split })
    {
        addAndMakeVisible (*button);
        button->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a242c));
    }
    wall.setClickingTogglesState (true);
    split.setClickingTogglesState (true);
    wall.setTooltip ("Puts reverb before drive and amp, the Shields wall-of-sound order. Turn it off to drag the board into your own order. Knob lanes stay on the same slots.");
    split.setTooltip ("Run Path A and Path B together after the series pedals, and mix them. Use it for two amps.");
    prev.setTooltip ("Previous preset in this category.");
    next.setTooltip ("Next preset in this category.");
    save.setTooltip ("Save the board, the order, and every knob to ~/Music/GazeBoard/Presets.");
    rename.setTooltip ("Rename the selected user preset file.");
    remove.setTooltip ("Delete the selected user preset file.");
    import.setTooltip ("Load a .gazeboard file into this board.");
    exportBtn.setTooltip ("Write this board to a .gazeboard file.");
    prev.onClick = [this] { selectEntry (entryIndex - 1); };
    next.onClick = [this] { selectEntry (entryIndex + 1); };
    save.onClick = [this] { saveUser(); };
    rename.onClick = [this] { renameUser(); };
    remove.onClick = [this] { deleteUser(); };
    import.onClick = [this] { importFile(); };
    exportBtn.onClick = [this] { exportFile(); };

    category.addItem ("All", 1);
    category.addItem ("Init", 2);
    category.addItem ("Generic", 3);
    category.addItem ("Signature", 4);
    category.addItem ("User", 5);
    category.setSelectedId (1, juce::dontSendNotification);
    category.onChange = [this]
    {
        entryIndex = 0;
        rebuildPresetList (false);
        if (! entries.empty())
            selectEntry (0);
    };
    category.setTooltip ("Factory categories, plus boards you have saved.");
    addAndMakeVisible (category);

    presets.onChange = [this]
    {
        if (! suppress)
            selectEntry (presets.getSelectedItemIndex());
    };
    presets.setTooltip ("Factory programs and your saved boards.");
    addAndMakeVisible (presets);

    nameBox.setText ("Init", juce::dontSendNotification);
    nameBox.setTooltip ("Name used when you save or rename a user board.");
    addAndMakeVisible (nameBox);

    auto bindKnob = [this] (const char* id, float reset, const juce::String& title, const juce::String& help)
    {
        auto* raw = processor.apvts.getParameter (id);
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (raw);
        auto knob = std::make_unique<Knob> (*ranged, reset, title, false);
        knob->setHelp (help);
        addAndMakeVisible (*knob);
        return knob;
    };
    inKnob = bindKnob ("in_db", 0.f, "In", "Input gain, before the first pedal.");
    outKnob = bindKnob ("out_db", 0.f, "Out", "Output gain, after the width and the safety limiter.");
    mixKnob = bindKnob ("ab_mix", 50.f, "A/B", "Mix between path A and path B when Split is on. Left is A.");

    wallAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "wall", wall);
    splitAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "split", split);

    for (int i = 0; i < kSlots; ++i)
    {
        pedal[i] = std::make_unique<Pedal> (*this, i);
        addAndMakeVisible (*pedal[i]);
    }

    lastProgram = processor.getCurrentProgram();
    rebuildPresetList (true);
    setSize (kEditorW, kEditorH);
    startTimerHz (30);
    // The host window often does not exist yet. A later show, or this
    // backstop, measures it once the saved position has been applied.
    scheduleScreenFit();
}

Editor::~Editor()
{
    windowFitAlive = false;
    windowFitSessionDone = true;
    setLookAndFeel (nullptr);
}

void Editor::scheduleScreenFit()
{
    if (! windowFitAlive || windowFitSessionDone || windowFitPending || windowFitApplying)
        return;
    const int delay = windowFitPasses == 0 ? 50 : 250;
    windowFitPending = true;
    juce::Component::SafePointer<Editor> safe (this);
    juce::Timer::callAfterDelay (delay, [safe]
    {
        if (safe != nullptr)
            safe->applyScreenFit();
    });
}

void Editor::resetScreenFit()
{
    if (windowFitSessions >= 3)
        return;
    ++windowFitSessions;
    windowFitSessionDone = false;
    windowFitAttempt = 0;
    windowFitPasses = 0;
    windowFitNeedsVerify = false;
    windowFitCheckedWhileVisible = false;
}

void Editor::visibilityChanged()
{
    if (! windowFitAlive)
        return;
    if (! isShowing())
    {
        windowFitSawHide = true;
        return;
    }
    // A fresh show after the window was hidden, or the first show after the
    // early checks gave up, gets one new placement pass. Drags while the
    // window stays open do not.
    if (windowFitSessionDone && (windowFitSawHide || ! windowFitCheckedWhileVisible))
        resetScreenFit();
    windowFitSawHide = false;
    scheduleScreenFit();
}

void Editor::parentHierarchyChanged()
{
    if (! windowFitAlive || windowFitSessionDone || getPeer() == nullptr || ! isShowing())
        return;
    scheduleScreenFit();
}

void Editor::applyScreenFit()
{
    windowFitPending = false;
    if (! windowFitAlive || windowFitSessionDone)
        return;
    if (++windowFitAttempt > 30)
    {
        windowFitSessionDone = true;
        return;
    }
    if (juce::Desktop::getInstance().getNumDraggingMouseSources() > 0)
    {
        windowFitCheckedWhileVisible = true;
        windowFitSessionDone = true;
        return;
    }

    windowFitApplying = true;
    const auto result = recoverEditorWindow (*this, kMinW, kMinH, kMaxW, kMaxH, kAspect);
    windowFitApplying = false;

    if (result == WindowFitResult::notReady)
    {
        scheduleScreenFit();
        return;
    }

    windowFitCheckedWhileVisible = true;
    ++windowFitPasses;
    if (result == WindowFitResult::corrected)
    {
        windowFitNeedsVerify = true;
        if (windowFitPasses >= 5)
            windowFitSessionDone = true;
        else
            scheduleScreenFit();
        return;
    }

    if ((windowFitNeedsVerify && windowFitPasses >= 2) || windowFitPasses >= 3)
        windowFitSessionDone = true;
    else
        scheduleScreenFit();
}

bool Editor::wallOn() const
{
    if (auto* v = processor.apvts.getRawParameterValue ("wall"))
        return v->load() >= 0.5f;
    return false;
}

juce::File Editor::presetFolder() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("GazeBoard").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

std::vector<int> Editor::signalOrder() const
{
    const auto state = processor.currentState();
    const auto order = computeOrder (state);
    std::vector<int> v;
    bool seen[kSlots] = {};
    auto push = [&] (const int* list, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            v.push_back (list[i]);
            seen[list[i]] = true;
        }
    };
    push (order.series, order.nSeries);
    push (order.pathA, order.nA);
    push (order.pathB, order.nB);
    push (order.post, order.nPost);
    for (int i = 0; i < kSlots; ++i)
        if (! seen[i])
            v.push_back (i);
    return v;
}

void Editor::rebuildPresetList (bool syncToProgram)
{
    entries.clear();
    const auto cat = category.getText();
    auto take = [&] (const Preset& p, int index)
    {
        const juce::String c (p.category);
        if (cat == "All" || cat == c || (cat == "Init" && c == "Init"))
            entries.push_back ({ false, index, {}, p.name });
    };
    if (cat != "User")
        for (int i = 0; i < presetCount(); ++i)
            take (preset (i), i);
    if (cat == "All" || cat == "User")
    {
        for (const auto& file : presetFolder().findChildFiles (juce::File::findFiles, false, "*.gazeboard"))
        {
            juce::String text = file.loadFileAsString();
            std::string name;
            EngineState state;
            if (readPresetText (text.toStdString(), name, state))
                entries.push_back ({ true, -1, file, name.empty() ? file.getFileNameWithoutExtension() : juce::String (name) });
        }
    }
    if (syncToProgram && ! userBoard)
    {
        entryIndex = 0;
        for (int i = 0; i < (int) entries.size(); ++i)
            if (! entries[(size_t) i].user && entries[(size_t) i].program == processor.getCurrentProgram())
                entryIndex = i;
    }
    suppress = true;
    presets.clear (juce::dontSendNotification);
    for (int i = 0; i < (int) entries.size(); ++i)
        presets.addItem (entries[(size_t) i].name, i + 1);
    if (! entries.empty())
    {
        entryIndex = juce::jlimit (0, (int) entries.size() - 1, entryIndex);
        presets.setSelectedItemIndex (entryIndex, juce::dontSendNotification);
        nameBox.setText (entries[(size_t) entryIndex].name, juce::dontSendNotification);
    }
    suppress = false;
}

void Editor::selectEntry (int index)
{
    if (entries.empty())
        return;
    index = juce::jlimit (0, (int) entries.size() - 1, index);
    entryIndex = index;
    suppress = true;
    presets.setSelectedItemIndex (index, juce::dontSendNotification);
    suppress = false;
    const auto& entry = entries[(size_t) index];
    nameBox.setText (entry.name, juce::dontSendNotification);
    if (! entry.user)
    {
        userBoard = false;
        processor.setCurrentProgram (entry.program);
        lastProgram = processor.getCurrentProgram();
    }
    else
    {
        std::string name;
        EngineState state;
        if (readPresetText (entry.file.loadFileAsString().toStdString(), name, state))
        {
            userBoard = true;
            processor.applyState (state);
        }
    }
    for (int i = 0; i < kSlots; ++i)
        if (pedal[i] != nullptr)
            pedal[i]->rebuild();
    relayout();
}

void Editor::saveUser()
{
    const auto name = safePresetName (nameBox.getText());
    auto file = presetFolder().getChildFile (name + ".gazeboard");
    file.replaceWithText (writePresetText (name.toStdString(), processor.currentState()));
    userBoard = true;
    category.setSelectedId (5, juce::dontSendNotification);
    rebuildPresetList (false);
    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].file == file)
            entryIndex = i;
    suppress = true;
    presets.setSelectedItemIndex (entryIndex, juce::dontSendNotification);
    suppress = false;
    nameBox.setText (name, juce::dontSendNotification);
}

void Editor::renameUser()
{
    if (entryIndex < 0 || entryIndex >= (int) entries.size() || ! entries[(size_t) entryIndex].user)
        return;
    const auto name = safePresetName (nameBox.getText());
    auto& entry = entries[(size_t) entryIndex];
    auto dest = presetFolder().getChildFile (name + ".gazeboard");
    dest.replaceWithText (writePresetText (name.toStdString(), processor.currentState()));
    if (entry.file != dest)
        entry.file.deleteFile();
    rebuildPresetList (false);
    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].file == dest)
            entryIndex = i;
    suppress = true;
    presets.setSelectedItemIndex (entryIndex, juce::dontSendNotification);
    suppress = false;
}

void Editor::deleteUser()
{
    if (entryIndex < 0 || entryIndex >= (int) entries.size() || ! entries[(size_t) entryIndex].user)
        return;
    entries[(size_t) entryIndex].file.deleteFile();
    userBoard = false;
    rebuildPresetList (false);
    if (! entries.empty())
        selectEntry (0);
}

void Editor::importFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Import a GazeBoard preset", presetFolder(), "*.gazeboard");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& box)
                          {
                              const auto file = box.getResult();
                              std::string name;
                              EngineState state;
                              if (file.existsAsFile() && readPresetText (file.loadFileAsString().toStdString(), name, state))
                              {
                                  userBoard = true;
                                  processor.applyState (state);
                                  nameBox.setText (name.empty() ? file.getFileNameWithoutExtension() : juce::String (name), juce::dontSendNotification);
                                  for (int i = 0; i < kSlots; ++i)
                                      if (pedal[i] != nullptr)
                                          pedal[i]->rebuild();
                                  relayout();
                              }
                          });
}

void Editor::exportFile()
{
    const auto name = safePresetName (nameBox.getText());
    chooser = std::make_unique<juce::FileChooser> ("Export a GazeBoard preset", presetFolder().getChildFile (name + ".gazeboard"), "*.gazeboard");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, name] (const juce::FileChooser& box)
                          {
                              auto file = box.getResult();
                              if (file == juce::File())
                                  return;
                              if (! file.hasFileExtension ("gazeboard"))
                                  file = file.withFileExtension ("gazeboard");
                              file.replaceWithText (writePresetText (name.toStdString(), processor.currentState()));
                          });
}

void Editor::assignType (int slot, int type)
{
    auto setActual = [this] (const juce::String& id, float actual)
    {
        if (auto* p = processor.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (actual));
            p->endChangeGesture();
        }
    };
    setActual (slotParam (slot, "type"), (float) type);
    setActual (slotParam (slot, "bypass"), type == Empty ? 1.f : 0.f);
    if (type != Empty)
        for (int k = 0; k < kKnobs; ++k)
            if (knobInfo (type, k).name != nullptr)
                setActual (knobParam (slot, k), knobInfo (type, k).def);
    if (pedal[slot] != nullptr)
        pedal[slot]->rebuild();
    relayout();
}

void Editor::assignPath (int slot, int path)
{
    if (auto* p = processor.apvts.getParameter (slotParam (slot, "path")))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) path));
        p->endChangeGesture();
    }
    relayout();
}

void Editor::swapWithNext (int slot)
{
    const auto order = signalOrder();
    int at = 0;
    for (int i = 0; i < (int) order.size(); ++i)
        if (order[(size_t) i] == slot)
            at = i;
    const int other = order[(size_t) ((at + 1) % (int) order.size())];
    auto state = processor.currentState();
    const float a = state.slot[slot].pos;
    const float b = state.slot[other].pos;
    auto setActual = [this] (const juce::String& id, float actual)
    {
        if (auto* p = processor.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (actual));
            p->endChangeGesture();
        }
    };
    setActual (slotParam (slot, "pos"), b);
    setActual (slotParam (other, "pos"), a);
    relayout();
}

void Editor::finishDrag (int slot)
{
    if (wallOn() || pedal[slot] == nullptr)
        return;
    const auto centre = pedal[slot]->getBounds().getCentre();
    int target = slot;
    int best = 1000000;
    for (int i = 0; i < kSlots; ++i)
    {
        if (pedal[i] == nullptr)
            continue;
        const int d = pedal[i]->getBounds().getCentre().getDistanceFrom (centre);
        if (i != slot && d < best)
        {
            best = d;
            target = i;
        }
    }
    if (target == slot || best > 220)
        return;
    auto state = processor.currentState();
    const float a = state.slot[slot].pos;
    const float b = state.slot[target].pos;
    auto setActual = [this] (const juce::String& id, float actual)
    {
        if (auto* p = processor.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (actual));
            p->endChangeGesture();
        }
    };
    setActual (slotParam (slot, "pos"), std::fabs (a - b) < 0.001f ? b + 0.05f : b);
    setActual (slotParam (target, "pos"), a);
}

void Editor::relayout()
{
    resized();
}

void Editor::timerCallback()
{
    inMeter = juce::jmax (processor.meterIn(), inMeter * 0.82f);
    outMeter = juce::jmax (processor.meterOut(), outMeter * 0.82f);
    const int program = processor.getCurrentProgram();
    if (! userBoard && program != lastProgram)
    {
        lastProgram = program;
        for (int i = 0; i < (int) entries.size(); ++i)
        {
            if (! entries[(size_t) i].user && entries[(size_t) i].program == program)
            {
                entryIndex = i;
                suppress = true;
                presets.setSelectedItemIndex (i, juce::dontSendNotification);
                suppress = false;
                nameBox.setText (entries[(size_t) i].name, juce::dontSendNotification);
                for (int s = 0; s < kSlots; ++s)
                    if (pedal[s] != nullptr)
                        pedal[s]->rebuild();
                break;
            }
        }
    }
    juce::String key;
    for (int slot : signalOrder())
        key << slot << ":";
    if (auto* w = processor.apvts.getRawParameterValue ("wall"))
        key << (w->load() >= 0.5f ? "W" : "w");
    if (auto* s = processor.apvts.getRawParameterValue ("split"))
        key << (s->load() >= 0.5f ? "S" : "s");
    for (int i = 0; i < kSlots; ++i)
        if (auto* t = processor.apvts.getRawParameterValue (slotParam (i, "type")))
            key << (int) std::lround (t->load()) << ",";
    if (key != orderKey && dragSlot < 0)
    {
        orderKey = key;
        for (int i = 0; i < kSlots; ++i)
            if (pedal[i] != nullptr)
                pedal[i]->rebuild();
        relayout();
    }
    repaint();
}

void Editor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff140e11));
    auto top = getLocalBounds().removeFromTop (118).toFloat();
    juce::ColourGradient metal (juce::Colour (0xff4a545c), top.getTopLeft(), juce::Colour (0xff2a3138), top.getBottomLeft(), false);
    g.setGradientFill (metal);
    g.fillRect (top);
    g.setColour (juce::Colour (0xffd7c4a2));
    g.setFont (juce::FontOptions (26.f).withStyle ("Bold"));
    g.drawText ("GAZEBOARD", 18, 10, 240, 32, juce::Justification::left);
    g.setFont (juce::FontOptions (12.f));
    g.setColour (ink().withAlpha (0.8f));
    g.drawText ("shoegaze pedalboard  1.1", 20, 40, 240, 16, juce::Justification::left);

    auto board = boardArea.toFloat();
    juce::ColourGradient tolex (juce::Colour (0xff4a2430), board.getTopLeft(), juce::Colour (0xff2a141c), board.getBottomRight(), false);
    g.setGradientFill (tolex);
    g.fillRoundedRectangle (board, 14.f);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    for (float y = board.getY(); y < board.getBottom(); y += 7.f)
        g.drawLine (board.getX(), y, board.getRight(), y + 18.f, 1.f);
    g.setColour (juce::Colour (0xffc4a574));
    g.drawRoundedRectangle (board, 14.f, 3.f);
    g.setColour (juce::Colour (0xff8d939a));
    g.fillRect (board.getX() + 10.f, board.getY() + 6.f, board.getWidth() - 20.f, 5.f);
    g.fillRect (board.getX() + 10.f, board.getBottom() - 11.f, board.getWidth() - 20.f, 5.f);

    const auto order = signalOrder();
    auto cable = [&] (int from, int to, juce::Colour colour)
    {
        if (from < 0 || to < 0 || pedal[from] == nullptr || pedal[to] == nullptr)
            return;
        const auto a = pedal[from]->jackInParent (false);
        const auto b = pedal[to]->jackInParent (true);
        juce::Path path;
        path.startNewSubPath (a);
        const float midY = (a.y + b.y) * 0.5f + (std::fabs (a.x - b.x) < 40.f ? 14.f : 8.f);
        path.cubicTo (a.x + 24.f, midY, b.x - 24.f, midY, b.x, b.y);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.strokePath (path, juce::PathStrokeType (6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    const auto state = processor.currentState();
    const auto routed = computeOrder (state);
    std::vector<int> series (routed.series, routed.series + routed.nSeries);
    std::vector<int> pathA (routed.pathA, routed.pathA + routed.nA);
    std::vector<int> pathB (routed.pathB, routed.pathB + routed.nB);
    auto link = [&] (const std::vector<int>& list, juce::Colour colour)
    {
        for (size_t i = 1; i < list.size(); ++i)
            cable ((int) list[i - 1], (int) list[i], colour);
    };
    link (series, juce::Colour (0xffe6c27a));
    link (pathA, juce::Colour (0xff8d2a2a));
    link (pathB, juce::Colour (0xff24508d));
    if (! series.empty() && ! pathA.empty())
        cable (series.back(), pathA.front(), juce::Colour (0xff8d2a2a));
    if (! series.empty() && ! pathB.empty())
        cable (series.back(), pathB.front(), juce::Colour (0xff24508d));
    std::vector<int> post (routed.post, routed.post + routed.nPost);
    link (post, juce::Colour (0xffe6c27a));
    int intoEq = -1;
    if (! pathB.empty())
        intoEq = pathB.back();
    else if (! pathA.empty())
        intoEq = pathA.back();
    else if (! series.empty())
        intoEq = series.back();
    if (intoEq >= 0 && ! post.empty())
        cable (intoEq, post.front(), juce::Colour (0xffe6c27a));

    auto meter = [&] (juce::Rectangle<int> r, float amount, const juce::String& label)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.toFloat(), 3.f);
        auto fill = r;
        fill = fill.removeFromBottom (juce::roundToInt (r.getHeight() * juce::jlimit (0.f, 1.f, amount)));
        g.setColour (amount > 0.9f ? juce::Colour (0xffe05a4f) : juce::Colour (0xff7dce6a));
        g.fillRoundedRectangle (fill.toFloat(), 2.f);
        g.setColour (ink());
        g.setFont (juce::FontOptions (10.f));
        juce::ignoreUnused (label);
    };
    meter ({ getWidth() - 156, 22, 10, 52 }, inMeter, {});
    meter ({ getWidth() - 36, 22, 10, 52 }, outMeter, {});
}

void Editor::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (118);
    prev.setBounds (250, 16, 32, 28);
    category.setBounds (288, 16, 120, 28);
    presets.setBounds (414, 16, 250, 28);
    next.setBounds (670, 16, 32, 28);
    nameBox.setBounds (712, 16, 180, 28);
    save.setBounds (900, 16, 64, 28);
    rename.setBounds (968, 16, 72, 28);
    remove.setBounds (1044, 16, 68, 28);
    import.setBounds (250, 54, 72, 26);
    exportBtn.setBounds (328, 54, 72, 26);
    wall.setBounds (420, 54, 72, 26);
    split.setBounds (498, 54, 72, 26);
    if (mixKnob != nullptr)
        mixKnob->setBounds (580, 46, 64, 68);
    if (inKnob != nullptr)
        inKnob->setBounds (getWidth() - 220, 8, 52, 78);
    if (outKnob != nullptr)
        outKnob->setBounds (getWidth() - 100, 8, 52, 78);

    boardArea = area.reduced (18, 12);
    const auto order = signalOrder();
    const int cols = 6;
    const int rows = 2;
    const int gapX = 12;
    const int gapY = 18;
    const int cellW = (boardArea.getWidth() - gapX * (cols - 1)) / cols;
    const int cellH = (boardArea.getHeight() - gapY * (rows - 1)) / rows;
    for (int i = 0; i < (int) order.size() && i < kSlots; ++i)
    {
        const int slot = order[(size_t) i];
        const int col = i % cols;
        const int row = i / cols;
        if (pedal[slot] != nullptr)
            pedal[slot]->setBounds (boardArea.getX() + col * (cellW + gapX),
                                    boardArea.getY() + row * (cellH + gapY),
                                    cellW,
                                    cellH);
    }
    juce::ignoreUnused (top);
}

} // namespace gb
