#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace bimbieras {

// Slider that opens the FL standard parameter context menu (Link to
// controller / Create automation / Edit events ...) on right-click, so
// parameters are reachable directly from the channel rack, not only Patcher.
class MenuSlider : public juce::Slider {
public:
    std::function<void()> onContextMenu;

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onContextMenu) {
            onContextMenu();
            return;
        }
        juce::Slider::mouseDown(e);
    }
};

// TextButton with the same right-click -> FL parameter menu behaviour.
class MenuButton : public juce::TextButton {
public:
    std::function<void()> onContextMenu;

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onContextMenu) {
            onContextMenu();
            return;
        }
        juce::TextButton::mouseDown(e);
    }
};

} // namespace bimbieras