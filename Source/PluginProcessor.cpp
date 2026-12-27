#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String u (const char* s) { return juce::String::fromUTF8 (s); }
}

juce::AudioProcessorValueTreeState::ParameterLayout OrdProcessor::layout()
{
    using F = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using B = juce::AudioParameterBool;
    auto range = [] (float lo, float hi, float step) { return juce::NormalisableRange<float> (lo, hi, step); };
    auto pid = [] (const char* id) { return juce::ParameterID { id, 1 }; };

    return {
        std::make_unique<F> (pid ("threshold"), "Nivel de corte (dB)", range (-90.0f, 0.0f, 0.1f), -50.0f),
        std::make_unique<C> (pid ("mode"),     u ("Modo de detección"), juce::StringArray { "Silencio", "Actividad" }, 0),
        std::make_unique<C> (pid ("detector"), "Medidor", juce::StringArray { "RMS", "Peak" }, 0),
        std::make_unique<F> (pid ("preroll"),  "Pre-roll (ms)",  range (0.0f, 500.0f, 1.0f), 60.0f),
        std::make_unique<F> (pid ("postroll"), "Post-roll (ms)", range (0.0f, 1000.0f, 1.0f), 120.0f),
        std::make_unique<F> (pid ("minsil"),   u ("Silencio mínimo (ms)"), range (20.0f, 3000.0f, 1.0f), 250.0f),
        std::make_unique<F> (pid ("fadein"),   "Fade in (ms)",  range (0.0f, 100.0f, 0.5f), 5.0f),
        std::make_unique<F> (pid ("fadeout"),  "Fade out (ms)", range (0.0f, 100.0f, 0.5f), 10.0f),
        std::make_unique<B> (pid ("keeptime"), u ("Mantener sincronía"), false)
    };
}

OrdProcessor::OrdProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ORD", layout())
{
    folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ORD CLIP GAIN");
    statusText = u ("Pulsa Play o arrastra un audio");
    startTimerHz (30);
}

OrdProcessor::~OrdProcessor()
{
    stopTimer();
    pool.removeAllJobs (true, 20000);
    masterReference.clear();
}

bool OrdProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return in == l.getMainOutputChannelSet()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void OrdProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    finishCapture();
    rate = sampleRate;
    captureChannels = juce::jlimit (1, 2, getTotalNumInputChannels());
    const int size = juce::jmax ((int) (sampleRate * 4.0), blockSize * 4);
    fifoData.setSize (captureChannels, size);
    fifo.setTotalSize (size);
}

void OrdProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // El audio pasa intacto: este plugin no es un gate ni un procesador de volumen.
    bool playing = false;
    int64_t position = -1;
    if (auto* head = getPlayHead())
        if (auto info = head->getPosition())
        {
            playing = info->getIsPlaying() || info->getIsRecording();
            position = info->getTimeInSamples().orFallback (-1);
        }
    hostPosition = position;

    if (isNonRealtime() || buffer.getNumChannels() < captureChannels)
        return;

    const int n = buffer.getNumSamples();

    if (! capturing)
    {
        if (! armed || ! playing) return;
        armed = false;
        captureStart = position;
        expectedPosition = position;
        capturing = true;
    }
    else if (! playing || (position >= 0 && expectedPosition >= 0 && std::abs (position - expectedPosition) > n + 64))
    {
        capturing = false;          // parada o salto/loop del transporte
        captureEnded = true;
        return;
    }

    if (fifo.getFreeSpace() < n)
    {
        overflow = true;
        capturing = false;
        captureEnded = true;
        return;
    }

    const auto scope = fifo.write (n);
    for (int c = 0; c < captureChannels; ++c)
    {
        if (scope.blockSize1 > 0) fifoData.copyFrom (c, scope.startIndex1, buffer, c, 0, scope.blockSize1);
        if (scope.blockSize2 > 0) fifoData.copyFrom (c, scope.startIndex2, buffer, c, scope.blockSize1, scope.blockSize2);
    }
    if (position >= 0) expectedPosition = position + n;
}

void OrdProcessor::service()
{
    const bool ended = captureEnded.exchange (false);
    const int ready = fifo.getNumReady();

    if (ready > 0)
    {
        if (status != State::Capturing)
        {
            captured.assign ((size_t) captureChannels, {});
            setStatus (State::Capturing, u ("Capturando… detén el DAW para analizar"));
        }
        const auto scope = fifo.read (ready);
        for (size_t c = 0; c < captured.size(); ++c)
        {
            const float* d = fifoData.getReadPointer ((int) c);
            captured[c].insert (captured[c].end(), d + scope.startIndex1, d + scope.startIndex1 + scope.blockSize1);
            captured[c].insert (captured[c].end(), d + scope.startIndex2, d + scope.startIndex2 + scope.blockSize2);
        }
        sendChangeMessage();
    }

    const bool tooLong = status == State::Capturing && (double) ord::numSamples (captured) > maxMinutes * 60.0 * rate;
    if (status == State::Capturing && (ended || tooLong))
        finishCapture();
}

void OrdProcessor::finishCapture()
{
    capturing = false;
    armed = false;
    if (status != State::Capturing)
    {
        armed = current == nullptr;
        return;
    }
    captureEnded = false;

    if (fifo.getNumReady() > 0)
    {
        const auto scope = fifo.read (fifo.getNumReady());
        for (size_t c = 0; c < captured.size(); ++c)
        {
            const float* d = fifoData.getReadPointer ((int) c);
            captured[c].insert (captured[c].end(), d + scope.startIndex1, d + scope.startIndex1 + scope.blockSize1);
            captured[c].insert (captured[c].end(), d + scope.startIndex2, d + scope.startIndex2 + scope.blockSize2);
        }
    }

    auto c = std::make_shared<Clip>();
    c->audio = std::move (captured);
    captured = {};
    c->sampleRate = rate;
    c->timelineStart = captureStart;
    c->name = "captura";
    c->file = uniqueFile ("captura");

    float peak = 0.0f;
    for (const auto& ch : c->audio)
        for (float v : ch) peak = std::max (peak, std::abs (v));

    if (ord::numSamples (c->audio) == 0 || peak < 1.0e-5f)
    {
        armed = current == nullptr;
        setStatus (current != nullptr ? State::Ready : State::Waiting, u ("La captura no contenía señal"));
        return;
    }

    const bool saved = writeWav (c->file, c->audio, c->sampleRate, c->timelineStart);
    if (! saved) c->file = juce::File();
    publish (c, false);

    if (overflow.exchange (false))
        setStatus (State::Error, u ("Captura incompleta: se perdieron muestras"));
    else if (! saved)
        setStatus (State::Error, u ("No se pudo escribir en la carpeta de salida"));
}

void OrdProcessor::armCapture()
{
    if (busy()) return;
    armed = true;
    setStatus (current != nullptr ? State::Ready : State::Waiting, u ("Captura armada: pulsa Play"));
}

void OrdProcessor::loadFile (const juce::File& file)
{
    if (busy()) return;
    armed = false;
    const int gen = ++generation;
    setStatus (State::Processing, u ("Analizando audio…"));

    juce::WeakReference<OrdProcessor> weak (this);
    pool.addJob ([weak, file, gen]
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        std::shared_ptr<Clip> c;
        juce::String error;

        if (reader == nullptr)
            error = u ("Formato no compatible o archivo ilegible");
        else if (reader->lengthInSamples <= 0 || (double) reader->lengthInSamples > maxMinutes * 60.0 * reader->sampleRate)
            error = u ("El audio está vacío o supera 30 minutos");
        else
        {
            const int channels = juce::jlimit (1, 2, (int) reader->numChannels);
            const int length = (int) reader->lengthInSamples;
            juce::AudioBuffer<float> b (channels, length);
            if (! reader->read (&b, 0, length, 0, true, true))
                error = u ("Error al leer el archivo");
            else
            {
                c = std::make_shared<Clip>();
                for (int ch = 0; ch < channels; ++ch)
                    c->audio.emplace_back (b.getReadPointer (ch), b.getReadPointer (ch) + length);
                c->sampleRate = reader->sampleRate;
                c->file = file;
                c->name = file.getFileNameWithoutExtension();
            }
        }

        juce::MessageManager::callAsync ([weak, c, error, gen]
        {
            if (auto* p = weak.get(); p != nullptr && p->generation == gen)
            {
                if (c != nullptr) p->publish (c, false);
                else p->setStatus (State::Error, error);
            }
        });
    });
}

void OrdProcessor::publish (std::shared_ptr<Clip> c, bool keepHistory)
{
    c->env.build (c->audio, c->sampleRate);
    if (! keepHistory) history.clear();
    else if (current != nullptr)
    {
        history.push_back (current);
        if (history.size() > 8) history.erase (history.begin());
    }
    armed = false;
    current = c;
    status = c->isResult ? State::Done : State::Ready;
    statusText = c->isResult ? u ("Listo: arrastra el resultado") : u ("Listo para procesar");
    reanalyse();
}

void OrdProcessor::reanalyse()
{
    if (current != nullptr) detected = ord::detect (current->env, current->sampleRate, settings());
    else detected.clear();
    sendChangeMessage();
}

void OrdProcessor::cutAndRemove()
{
    if (current == nullptr || busy()) return;
    const auto s = settings();
    const auto regions = ord::detect (current->env, current->sampleRate, s);

    if (regions.empty()) { setStatus (State::Ready, u ("No hay nada que cortar con este nivel")); return; }
    int64_t removed = 0;
    for (const auto& r : regions) removed += r.length();
    if (removed >= ord::numSamples (current->audio))
    {
        setStatus (State::Error, u ("Se eliminaría todo el audio: ajusta el nivel"));
        return;
    }

    const int gen = ++generation;
    const auto source = current;
    const auto target = uniqueFile (source->name.upToFirstOccurrenceOf ("_ORD", false, false) + "_ORD");
    setStatus (State::Processing, u ("Procesando…"));

    juce::WeakReference<OrdProcessor> weak (this);
    pool.addJob ([weak, source, regions, s, target, gen]
    {
        auto c = std::make_shared<Clip>();
        c->audio = ord::render (source->audio, source->sampleRate, regions, s);
        c->sampleRate = source->sampleRate;
        c->file = target;
        c->name = source->name;
        c->spacesRemoved = (s.keepTiming ? 0 : source->spacesRemoved) + (int) regions.size();
        c->isResult = true;
        // El inicio en la línea de tiempo se conserva salvo que se recorte el principio
        c->timelineStart = source->timelineStart;
        if (c->timelineStart >= 0 && ! s.keepTiming && regions.front().start == 0)
            c->timelineStart += regions.front().end;

        const bool ok = writeWav (target, c->audio, c->sampleRate, c->timelineStart);

        juce::MessageManager::callAsync ([weak, c, ok, gen]
        {
            if (auto* p = weak.get(); p != nullptr && p->generation == gen)
            {
                if (ok) p->publish (c, true);
                else p->setStatus (State::Error, u ("No se pudo guardar el WAV"));
            }
        });
    });
}

void OrdProcessor::undo()
{
    if (! canUndo()) return;
    ++generation;
    current = history.back();
    history.pop_back();
    status = current->isResult ? State::Done : State::Ready;
    statusText = u ("Operación deshecha");
    reanalyse();
}

void OrdProcessor::reset()
{
    ++generation;
    capturing = false;
    captureEnded = false;
    fifo.read (fifo.getNumReady());
    captured = {};
    current.reset();
    history.clear();
    armed = true;
    status = State::Waiting;
    statusText = u ("Pulsa Play o arrastra un audio");
    reanalyse();
}

bool OrdProcessor::saveCopy (const juce::File& f)
{
    return current != nullptr && writeWav (f, current->audio, current->sampleRate, current->timelineStart);
}

juce::File OrdProcessor::uniqueFile (const juce::String& stem) const
{
    folder.createDirectory();
    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S");
    return folder.getNonexistentChildFile (juce::File::createLegalFileName (stem + "_" + stamp), ".wav");
}

bool OrdProcessor::writeWav (const juce::File& file, const ord::Audio& audio, double sampleRate, int64_t timelineStart)
{
    if (audio.empty() || ! file.getParentDirectory().createDirectory()) return false;

    // Se escribe en un temporal y luego se reemplaza: nunca queda un WAV a medias
    juce::TemporaryFile temp (file);
    auto stream = std::make_unique<juce::FileOutputStream> (temp.getFile());
    if (! stream->openedOk()) return false;

    juce::StringPairArray meta;
    if (timelineStart >= 0)
        meta = juce::WavAudioFormat::createBWAVMetadata ("ORD CLIP GAIN", "ORD", {}, juce::Time::getCurrentTime(),
                                                         timelineStart, {});
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), sampleRate,
                                                     (unsigned int) audio.size(), 32, meta, 0));
    if (writer == nullptr) return false;
    stream.release();

    std::vector<const float*> ptrs;
    for (const auto& ch : audio) ptrs.push_back (ch.data());
    const bool ok = writer->writeFromFloatArrays (ptrs.data(), (int) ptrs.size(), (int) ord::numSamples (audio));
    writer.reset();
    return ok && temp.overwriteTargetFileWithTemporary();
}

ord::Settings OrdProcessor::settings() const
{
    ord::Settings s;
    s.thresholdDb  = param ("threshold");
    s.mode         = param ("mode") > 0.5f ? ord::Mode::Activity : ord::Mode::Silence;
    s.detector     = param ("detector") > 0.5f ? ord::Detector::Peak : ord::Detector::Rms;
    s.preRollMs    = param ("preroll");
    s.postRollMs   = param ("postroll");
    s.minSilenceMs = param ("minsil");
    s.fadeInMs     = param ("fadein");
    s.fadeOutMs    = param ("fadeout");
    s.keepTiming   = param ("keeptime") > 0.5f;
    return s;
}

void OrdProcessor::setParam (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

double OrdProcessor::playheadProportion() const
{
    const int64_t pos = hostPosition;
    if (current == nullptr || current->isResult || current->timelineStart < 0 || pos < 0) return 0.0;
    const auto len = ord::numSamples (current->audio);
    const double x = len > 0 ? (double) (pos - current->timelineStart) / (double) len : 0.0;
    return x >= 0.0 && x <= 1.0 ? x : 0.0;   // fuera del fragmento: se muestra al inicio
}

void OrdProcessor::setStatus (State s, const juce::String& text)
{
    status = s;
    statusText = text;
    sendChangeMessage();
}

void OrdProcessor::getStateInformation (juce::MemoryBlock& data)
{
    auto tree = apvts.copyState();
    tree.setProperty ("file", current != nullptr ? current->file.getFullPathName() : juce::String(), nullptr);
    if (auto xml = tree.createXml()) copyXmlToBinary (*xml, data);
}

void OrdProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            const juce::String path = apvts.state.getProperty ("file").toString();
            if (path.isNotEmpty() && juce::File (path).existsAsFile())
            {
                // setStateInformation puede llegar desde otro hilo
                juce::WeakReference<OrdProcessor> weak (this);
                juce::MessageManager::callAsync ([weak, path] { if (auto* p = weak.get()) p->loadFile (juce::File (path)); });
            }
        }
}

juce::AudioProcessorEditor* OrdProcessor::createEditor() { return new OrdEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OrdProcessor(); }
