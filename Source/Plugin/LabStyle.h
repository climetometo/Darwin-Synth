#pragma once

#include "Session.h"
#include "Waveform.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace darwin::ui {

inline const juce::Colour background {0xff0b1316}, panel {0xff111e22}, raised {0xff17282b};
inline const juce::Colour border {0xff294044}, text {0xffedf6ec}, muted {0xffa2b9b5};
inline const juce::Colour teal {0xff95f1ca}, amber {0xffffc988};

inline juce::Font font(float size, bool bold = false)
{
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}

inline void surface(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour fill, juce::Colour edge = border)
{
    g.setColour(fill);
    g.fillRoundedRectangle(area, 12);
    g.setColour(edge);
    g.drawRoundedRectangle(area.reduced(.4f), 12, 1);
}

class LabStyle final : public juce::LookAndFeel_V4 {
public:
    LabStyle()
    {
        setColour(juce::Label::textColourId, text);
        setColour(juce::TextButton::buttonColourId, raised);
        setColour(juce::TextButton::textColourOffId, text);
        setColour(juce::TextButton::textColourOnId, background);
        setColour(juce::ComboBox::backgroundColourId, raised);
        setColour(juce::ComboBox::outlineColourId, border);
        setColour(juce::ComboBox::textColourId, text);
        setColour(juce::ComboBox::arrowColourId, teal);
        setColour(juce::PopupMenu::backgroundColourId, panel);
        setColour(juce::PopupMenu::textColourId, text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, border);
        setColour(juce::PopupMenu::highlightedTextColourId, text);
        setColour(juce::TextEditor::backgroundColourId, raised);
        setColour(juce::TextEditor::outlineColourId, border);
        setColour(juce::TextEditor::focusedOutlineColourId, teal);
        setColour(juce::TextEditor::textColourId, text);
        setColour(juce::TextEditor::highlightColourId, border);
        setColour(juce::Slider::textBoxTextColourId, text);
        setColour(juce::Slider::textBoxOutlineColourId, border);
        setColour(juce::Slider::thumbColourId, teal);
        setColour(juce::Slider::trackColourId, teal);
        setColour(juce::Slider::backgroundColourId, border);
        setColour(juce::ScrollBar::thumbColourId, border);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int height) override { return font(height >= 30 ? 13.0f : 12.0f, true); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(13.0f); }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& colour,
                              bool over, bool down) override
    {
        auto fill = button.isEnabled() ? colour : panel;
        if (over || down) fill = fill.brighter(down ? .24f : .12f);
        const auto bounds = button.getLocalBounds().toFloat().reduced(1);
        g.setColour(fill);
        g.fillRoundedRectangle(bounds, 6);
        g.setColour(button.hasKeyboardFocus(true) ? teal
                      : button.getToggleState() ? teal.withAlpha(.55f) : border);
        g.drawRoundedRectangle(bounds, 6, 1);
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool) override
    {
        const auto color = button.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId;
        g.setColour(button.isEnabled() ? button.findColour(color) : muted.withAlpha(.48f));
        g.setFont(getTextButtonFont(button, button.getHeight()));
        g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(5, 1), juce::Justification::centred, 1);
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button, bool over, bool down) override
    {
        const bool selected = button.getToggleState();
        drawButtonBackground(g, button, selected ? teal : raised, over, down);
        g.setColour(!button.isEnabled() ? muted.withAlpha(.45f) : selected ? background : muted);
        g.setFont(font(12.0f, true));
        g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(4),
                         juce::Justification::centred, 1);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<float>(1, 1, float(width - 2), float(height - 2));
        g.setColour(raised);
        g.fillRoundedRectangle(bounds, 6);
        g.setColour(box.hasKeyboardFocus(true) ? teal : border);
        g.drawRoundedRectangle(bounds, 6, 1);
        const auto x = bounds.getRight() - 13, y = bounds.getCentreY();
        juce::Path marker;
        marker.startNewSubPath(x - 4, y - 2); marker.lineTo(x, y + 2); marker.lineTo(x + 4, y - 2);
        g.setColour(teal.withAlpha(box.isEnabled() ? .85f : .3f));
        g.strokePath(marker, juce::PathStrokeType(1.25f));
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float unit,
                          float start, float end, juce::Slider&) override
    {
        const float radius = float(std::min(width, height)) * .41f;
        const float cx = float(x) + float(width) * .5f, cy = float(y) + float(height) * .5f;
        const float angle = start + (end - start) * unit;
        const juce::Rectangle<float> body(cx - radius + 4, cy - radius + 4, 2 * radius - 8, 2 * radius - 8);
        g.setGradientFill(juce::ColourGradient(raised.brighter(.22f), body.getTopLeft(),
                                               background, body.getBottomRight(), false));
        g.fillEllipse(body);
        g.setColour(border);
        g.drawEllipse(body, 1.f);
        juce::Path track;
        track.addCentredArc(cx, cy, radius, radius, 0, start, end, true);
        g.strokePath(track, juce::PathStrokeType(3, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path value;
        value.addCentredArc(cx, cy, radius, radius, 0, start, angle, true);
        g.setColour(teal);
        g.strokePath(value, juce::PathStrokeType(3, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine(cx + (radius - 14) * std::sin(angle), cy - (radius - 14) * std::cos(angle),
                   cx + (radius - 8) * std::sin(angle), cy - (radius - 8) * std::cos(angle), 2.2f);
    }
};

class LineageCanvas final : public juce::Component {
public:
    std::function<void(int)> onVisit;
    bool navigating = true;

    void rebuild(const EvolutionSession& session, int width)
    {
        nodes_.clear();
        current_ = session.cursor();
        std::array<int, EvolutionSession::maxGenerations> children {};
        int lanes = 0;
        for (const auto& g : session.history()) {
            int lane;
            int depth;
            if (g.parent < 0) {
                lane = lanes++;
                depth = 0;
            } else {
                lane = children[static_cast<std::size_t>(g.parent)]++ == 0 ? nodes_[g.parent].lane : lanes++;
                depth = nodes_[g.parent].depth + 1;
            }
            nodes_.push_back({g.parent, lane, depth});
        }
        setSize(std::max(width, 140 + lanes * 20), std::max(74, 16 + static_cast<int>(nodes_.size()) * rowHeight));
        repaint();
    }

    int currentRow() const noexcept { return std::max(0, current_ * rowHeight); }

    void paint(juce::Graphics& g) override
    {
        const auto clip = g.getClipBounds();
        if (nodes_.empty()) {
            g.setColour(muted);
            g.setFont(font(13));
            g.drawText("Generate a population to begin.", getLocalBounds().reduced(10), juce::Justification::centredLeft);
            return;
        }
        for (int i = 0; i < static_cast<int>(nodes_.size()); ++i) {
            if (nodes_[i].parent < 0) continue;
            const auto start = point(nodes_[i].parent), end = point(i);
            if (end.y < clip.getY() || start.y > clip.getBottom()) continue;
            juce::Path trace;
            trace.startNewSubPath(start);
            trace.cubicTo(start.x, end.y - 11, end.x, start.y + 11, end.x, end.y);
            g.setColour(i == current_ ? teal.withAlpha(.65f) : border.brighter(.16f));
            g.strokePath(trace, juce::PathStrokeType(1.4f));
        }
        for (int i = 0; i < static_cast<int>(nodes_.size()); ++i) {
            const auto centre = point(i);
            if (centre.y < clip.getY() - 16 || centre.y > clip.getBottom() + 16) continue;
            const bool selected = current_ == i;
            g.setColour(selected ? teal : muted);
            g.fillEllipse(centre.x - 3.5f, centre.y - 3.5f, 7, 7);
            const juce::Rectangle<int> capsule(int(centre.x) + 10, int(centre.y) - 10, 102, 20);
            g.setColour(selected ? teal : raised);
            g.fillRoundedRectangle(capsule.toFloat(), 5);
            g.setColour(selected ? background : text);
            g.setFont(font(11, selected));
            const auto origin = nodes_[i].parent < 0 ? juce::String("Root") : "Depth " + juce::String(nodes_[i].depth);
            g.drawText("G" + juce::String(i + 1) + "  /  " + origin, capsule.reduced(6, 1), juce::Justification::centredLeft);
        }
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        const int index = (event.y - 4) / rowHeight;
        if (navigating && event.y >= 4 && index >= 0 && index < static_cast<int>(nodes_.size()) && onVisit)
            onVisit(index);
    }

private:
    struct Node { int parent, lane, depth; };
    static constexpr int rowHeight = 29;
    juce::Point<float> point(int i) const { return {13.0f + nodes_[i].lane * 20.0f, 18.0f + i * float(rowHeight)}; }
    std::vector<Node> nodes_;
    int current_ = -1;
};

} // namespace darwin::ui
