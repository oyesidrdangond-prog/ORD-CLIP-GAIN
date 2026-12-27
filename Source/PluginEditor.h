// Interfaz: se dibuja en las coordenadas del diseño oficial (1536 x 1024) y se escala.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <functional>

class OrdEditor : public juce::AudioProcessorEditor,
                  public juce::FileDragAndDropTarget,
                  public juce::DragAndDropContainer,
                  private juce::ChangeListener,
                  private juce::Timer
{
public:
    static constexpr int designW = 1536, designH = 1024;

    explicit OrdEditor (OrdProcessor&);
    ~OrdEditor() override;

    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0b0a0f)); }
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void refresh();                       // sincroniza la vista con el procesador

private:
    class Canvas;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;

    OrdProcessor& processor;
    std::unique_ptr<Canvas> canvas;
    ord::Settings last;
    double lastPlayhead = -1.0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OrdEditor)
};
