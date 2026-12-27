// Procesador: captura/carga el audio, mantiene el análisis y genera los resultados.
// Un VST3 no puede editar los clips del DAW: el resultado es un WAV nuevo que se arrastra a la pista.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Core/ClipEngine.h"
#include <atomic>
#include <memory>

class OrdProcessor : public juce::AudioProcessor,
                     public juce::ChangeBroadcaster,
                     private juce::Timer
{
public:
    static constexpr double maxMinutes = 30.0;

    /** Versión inmutable del audio; cada corte crea una nueva y la anterior queda para Deshacer. */
    struct Clip
    {
        ord::Audio audio;
        ord::Envelope env;
        double sampleRate = 48000.0;
        juce::File file;             // WAV en disco con este audio
        juce::String name;
        int64_t timelineStart = -1;  // posición en el DAW, si se capturó
        int spacesRemoved = 0;
        bool isResult = false;
    };

    enum class State { Waiting, Capturing, Ready, Processing, Done, Error };

    OrdProcessor();
    ~OrdProcessor() override;

    // --- AudioProcessor
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ORD CLIP GAIN"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Operaciones (hilo de mensajes)
    void loadFile (const juce::File&);
    void cutAndRemove();
    void undo();
    void reset();                 // descarta el audio y vuelve a esperar
    void armCapture();
    void finishCapture();         // normalmente automático al detener el DAW
    bool saveCopy (const juce::File&);
    void reanalyse();
    void service();               // vacía la cola de captura (lo llama el timer y las pruebas)

    std::shared_ptr<const Clip> clip() const                { return current; }
    const std::vector<ord::Region>& regions() const         { return detected; }
    State state() const                                     { return status; }
    juce::String message() const                            { return statusText; }
    bool canUndo() const                                    { return ! history.empty() && status != State::Processing; }
    bool busy() const                                       { return status == State::Processing || status == State::Capturing; }
    double playheadProportion() const;
    ord::Settings settings() const;
    void setParam (const juce::String& id, float value);
    float param (const juce::String& id) const              { return apvts.getRawParameterValue (id)->load(); }
    juce::File outputFolder() const                         { return folder; }
    void setOutputFolder (const juce::File& f)              { folder = f; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void timerCallback() override { service(); }
    void setStatus (State, const juce::String&);
    void publish (std::shared_ptr<Clip>, bool keepHistory);
    static bool writeWav (const juce::File&, const ord::Audio&, double sampleRate, int64_t timelineStart);
    juce::File uniqueFile (const juce::String& stem) const;

    std::shared_ptr<const Clip> current;
    std::vector<std::shared_ptr<const Clip>> history;
    std::vector<ord::Region> detected;
    State status = State::Waiting;
    juce::String statusText;
    juce::File folder;
    int generation = 0;           // invalida trabajos en segundo plano tras RESET

    // Captura: el hilo de audio solo escribe en una FIFO preasignada (sin bloqueos ni reservas)
    juce::AbstractFifo fifo { 1 };
    juce::AudioBuffer<float> fifoData;
    std::atomic<bool> armed { true }, capturing { false }, captureEnded { false }, overflow { false };
    std::atomic<int64_t> captureStart { -1 }, hostPosition { -1 };
    ord::Audio captured;
    int captureChannels = 2;
    int64_t expectedPosition = -1;
    double rate = 48000.0;

    juce::ThreadPool pool { 1 };
    JUCE_DECLARE_WEAK_REFERENCEABLE (OrdProcessor)
    JUCE_DECLARE_NON_COPYABLE (OrdProcessor)
};
