// Prueba de extremo a extremo: captura desde un transporte simulado, corte, WAV, deshacer, carga e interfaz.
// Uso opcional: PluginTests <carpeta> guarda ahí capturas de la interfaz.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FALLO linea %d: %s\n", __LINE__, #c); ++failures; } } while (0)

struct Head : juce::AudioPlayHead
{
    bool playing = false;
    int64_t pos = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setIsPlaying (playing);
        i.setTimeInSamples (pos);
        return i;
    }
};

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static void waitFor (OrdProcessor& p)
{
    for (int i = 0; i < 500 && p.state() == OrdProcessor::State::Processing; ++i) pump (10);
}

// Frases tipo voz separadas por tres silencios, parecido al diseño
static float voice (double t, juce::Random& rng)
{
    const double total = 12.0, p = t / total;
    const double gaps[3][2] = { { 0.233, 0.287 }, { 0.541, 0.598 }, { 0.820, 0.875 } };
    for (auto& g : gaps)
        if (p >= g[0] && p < g[1]) return 0.0002f * (rng.nextFloat() - 0.5f);
    const double syllable = std::pow (std::abs (std::sin (t * 7.3) * std::sin (t * 2.9 + 1.0)), 1.5);
    const double amp = 0.03 + 0.8 * syllable * (0.55 + 0.45 * std::sin (t * 23.0));
    return (float) (amp * (0.35 + 0.65 * rng.nextFloat()) * std::sin (t * 2.0 * 3.14159265 * 180.0));
}

static void shot (juce::Component& c, const juce::File& f)
{
    const auto img = c.createComponentSnapshot (c.getLocalBounds());
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat().writeImageToStream (img, out);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ord_tests");
    dir.deleteRecursively();
    const auto shots = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1])) : juce::File();

    OrdProcessor p;
    p.setOutputFolder (dir);
    Head head;
    p.setPlayHead (&head);
    p.setRateAndBufferSizeDetails (48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    editor->setSize (OrdEditor::designW, OrdEditor::designH);
    pump (50);
    if (shots != juce::File()) { shots.createDirectory(); shot (*editor, shots.getChildFile ("vacio.png")); }

    juce::Random rng (7);
    juce::AudioBuffer<float> block (2, 512);
    juce::MidiBuffer midi;
    head.playing = true;
    head.pos = 96000;
    const int blocks = 12 * 48000 / 512;
    bool passthrough = true;
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float v = voice ((b * 512 + i) / 48000.0, rng);
            block.setSample (0, i, v);
            block.setSample (1, i, v);
        }
        juce::AudioBuffer<float> copy (block);
        p.processBlock (block, midi);
        for (int i = 0; i < 512; ++i) passthrough = passthrough && block.getSample (0, i) == copy.getSample (0, i);
        head.pos += 512;
        if (b % 50 == 0) p.service();
    }
    CHECK (passthrough);
    head.playing = false;
    p.processBlock (block, midi);
    p.service();

    CHECK (p.state() == OrdProcessor::State::Ready);
    CHECK (p.clip() != nullptr && ord::numSamples (p.clip()->audio) == blocks * 512);
    CHECK (p.clip()->timelineStart == 96000);
    CHECK (p.regions().size() == 3);
    const auto originalFile = p.clip()->file;
    const auto originalBytes = originalFile.getSize();
    CHECK (originalFile.existsAsFile());
    pump (100);
    if (shots != juce::File()) shot (*editor, shots.getChildFile ("detectado.png"));

    p.setParam ("threshold", -90.0f);
    p.reanalyse();
    CHECK (p.regions().empty());
    p.setParam ("threshold", -50.0f);
    p.reanalyse();

    const auto before = ord::numSamples (p.clip()->audio);
    p.cutAndRemove();
    waitFor (p);
    CHECK (p.state() == OrdProcessor::State::Done);
    CHECK (p.clip()->spacesRemoved == 3);
    CHECK (ord::numSamples (p.clip()->audio) < before);
    CHECK (originalFile.getSize() == originalBytes);          // el original queda intacto
    const auto result = p.clip()->file;
    const auto resultLength = ord::numSamples (p.clip()->audio);
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (result));
        CHECK (r != nullptr && r->lengthInSamples == resultLength && r->numChannels == 2);
    }
    pump (100);
    if (shots != juce::File()) shot (*editor, shots.getChildFile ("cortado.png"));

    p.undo();
    for (auto* canvas : editor->getChildren())
        for (auto* child : canvas->getChildren())
            if (auto* b = dynamic_cast<juce::Button*> (child); b != nullptr && b->getName() == "Ajustes")
                b->triggerClick();
    pump (150);
    if (shots != juce::File()) shot (*editor, shots.getChildFile ("ajustes.png"));
    CHECK (ord::numSamples (p.clip()->audio) == before);

    // Guardar/restaurar estado y cargar un archivo
    p.setParam ("threshold", -42.0f);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    OrdProcessor q;
    q.setOutputFolder (dir);
    q.setStateInformation (state.getData(), (int) state.getSize());
    pump (200);
    waitFor (q);
    CHECK (std::abs (q.param ("threshold") + 42.0f) < 0.01f);
    CHECK (q.clip() != nullptr && ord::numSamples (q.clip()->audio) == before);

    q.loadFile (dir.getChildFile ("no_existe.wav"));
    waitFor (q);
    CHECK (q.state() == OrdProcessor::State::Error);
    q.reset();
    CHECK (q.clip() == nullptr && q.state() == OrdProcessor::State::Waiting);

    editor.reset();
    std::printf (failures == 0 ? "Plugin: todas las pruebas OK\n" : "Plugin: %d fallos\n", failures);
    return failures == 0 ? 0 : 1;
}
