#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <chrono>
#include <iostream>

inline juce::Button* findButton(juce::Component& area, const juce::String& label)
{
    for (auto* child : area.getChildren()) {
        if (auto* button = dynamic_cast<juce::Button*>(child))
            if (button->getButtonText() == label) return button;
        if (auto* nested = findButton(*child, label)) return nested;
    }
    return nullptr;
}

class EditorExercise final : private juce::Timer {
public:
    EditorExercise(juce::AudioProcessorEditor& editor, const juce::File& capture)
        : editor_(editor), capture_(capture), deadline_(std::chrono::steady_clock::now() + std::chrono::seconds(10))
    {
        startTimerHz(30);
    }

    bool passed() const noexcept { return passed_; }

private:
    void timerCallback() override
    {
        if (std::chrono::steady_clock::now() >= deadline_) { finish(false); return; }
        auto* play = findButton(editor_, "Play");
        auto* evolve = findButton(editor_, "Evolve");
        auto* parent = findButton(editor_, "Parent");
        if (play == nullptr || evolve == nullptr || parent == nullptr) { finish(false); return; }
        if (step_ == 0 && parent->isEnabled()) {
            parent->setToggleState(true, juce::sendNotificationSync);
            step_ = 1;
        } else if (step_ == 1 && evolve->isEnabled()) {
            evolve->triggerClick();
            step_ = 2;
        } else if (step_ == 2 && !evolve->isEnabled()) {
            checkAt_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(1400);
            step_ = 3;
        } else if (step_ == 3 && std::chrono::steady_clock::now() >= checkAt_) {
            auto status = hasGenerationTwo();
            if (!status) return;
            auto image = editor_.createComponentSnapshot(editor_.getLocalBounds());
            if (!image.isValid() || image.getWidth() < 1000 || image.getHeight() < 670) { finish(false); return; }
            if (capture_ != juce::File{}) {
                auto stream = capture_.createOutputStream();
                if (!stream || !stream->setPosition(0) || stream->truncate().failed()
                    || !juce::PNGImageFormat().writeImageToStream(image, *stream)) {
                    finish(false);
                    return;
                }
            }
            editor_.setSize(1000, 670);
            image = editor_.createComponentSnapshot(editor_.getLocalBounds());
            finish(image.isValid() && image.getWidth() == 1000 && image.getHeight() == 670);
        }
    }

    bool hasGenerationTwo() const
    {
        for (auto* component : editor_.getChildren()) {
            if (const auto* label = dynamic_cast<juce::Label*>(component))
                if (label->getText().startsWith("Generation 2 ready")) return true;
        }
        return false;
    }

    void finish(bool pass)
    {
        if (!pass) {
            std::cerr << "Editor scenario did not complete at step " << step_ << '\n';
            for (auto* component : editor_.getChildren())
                if (const auto* label = dynamic_cast<juce::Label*>(component))
                    if (label->getText().contains("Generation") || label->getText().contains("offspring"))
                        std::cerr << label->getText() << '\n';
        }
        passed_ = pass;
        stopTimer();
        juce::MessageManager::getInstance()->stopDispatchLoop();
    }

    juce::AudioProcessorEditor& editor_;
    juce::File capture_;
    std::chrono::steady_clock::time_point deadline_, checkAt_;
    int step_ = 0;
    bool passed_ = false;
};

inline bool verifyEditor(juce::AudioProcessor& processor, const juce::File& capture)
{
    const std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditorIfNeeded());
    if (!editor) return false;
    EditorExercise exercise(*editor, capture);
    juce::MessageManager::getInstance()->runDispatchLoop();
    return exercise.passed();
}
