#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
using juce::Colour;
using R = juce::Rectangle<float>;

const Colour gold (0xfff6b80e), goldLight (0xffffd45a), red (0xffff3038), text (0xffe8e8ec),
             dim (0xff9a9aa4), violet (0xff6a2bd9), line (0xff3a3842);

juce::String u (const char* s) { return juce::String::fromUTF8 (s); }

enum class Face { Medium, Bold, Italic };

juce::Font font (Face f, float height, float kerning = 0.0f)
{
    static auto medium = juce::Typeface::createSystemTypefaceFor (BinaryData::MontserratMedium_ttf, BinaryData::MontserratMedium_ttfSize);
    static auto bold   = juce::Typeface::createSystemTypefaceFor (BinaryData::MontserratBold_ttf,   BinaryData::MontserratBold_ttfSize);
    static auto italic = juce::Typeface::createSystemTypefaceFor (BinaryData::MontserratItalic_ttf, BinaryData::MontserratItalic_ttfSize);
    auto t = f == Face::Bold ? bold : f == Face::Italic ? italic : medium;
    return juce::Font (juce::FontOptions (t).withHeight (height)).withExtraKerningFactor (kerning);
}

void label (juce::Graphics& g, const juce::String& s, R r, Face f, float h, Colour c,
            juce::Justification j = juce::Justification::centred, float kerning = 0.0f)
{
    g.setColour (c);
    g.setFont (font (f, h, kerning));
    g.drawText (s, r, j, false);
}

void panel (juce::Graphics& g, R r, float radius, Colour top, Colour bottom, Colour edgeA, Colour edgeB)
{
    g.setGradientFill ({ top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false });
    g.fillRoundedRectangle (r, radius);
    g.setGradientFill ({ edgeA, r.getX(), r.getY(), edgeB, r.getRight(), r.getBottom(), false });
    g.drawRoundedRectangle (r, radius, 2.0f);
}

void scissors (juce::Graphics& g, R r, Colour c)
{
    const float w = r.getWidth(), h = r.getHeight(), x = r.getX(), y = r.getY();
    const float t = w * 0.13f, rad = w * 0.17f;
    g.setColour (c);
    g.drawEllipse (x + t * 0.5f, y + h - 2 * rad - t * 0.5f, 2 * rad, 2 * rad, t);
    g.drawEllipse (x + w - 2 * rad - t * 0.5f, y + h - 2 * rad - t * 0.5f, 2 * rad, 2 * rad, t);
    for (bool mirror : { false, true })
    {
        juce::Path p;
        p.startNewSubPath (x + w * 0.10f, y);
        p.lineTo (x + w * 0.30f, y + h * 0.04f);
        p.lineTo (x + w * 0.80f, y + h * 0.66f);
        p.lineTo (x + w * 0.66f, y + h * 0.74f);
        p.closeSubPath();
        if (mirror) p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, r.getCentreX(), r.getCentreY()));
        g.fillPath (p);
    }
}

void waveIcon (juce::Graphics& g, float x, float cy, float scale, Colour c)
{
    const float hs[] = { 8, 22, 44, 58, 30, 40, 14 };
    g.setColour (c);
    for (int i = 0; i < 7; ++i)
        g.fillRoundedRectangle (x + (float) i * 8.5f * scale, cy - hs[i] * scale * 0.5f, 4.5f * scale, hs[i] * scale, 2.0f * scale);
}

//==============================================================================
/** Botón invisible o pintado a medida. */
struct Hit : juce::Button
{
    std::function<void (juce::Graphics&, R, bool over, bool down)> draw;
    Hit (const juce::String& name) : juce::Button (name)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTitle (name);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        if (draw) draw (g, getLocalBounds().toFloat(), over, down);
    }
};

struct SliderLook : juce::LookAndFeel_V4
{
    SliderLook()
    {
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, line);
        setColour (juce::PopupMenu::backgroundColourId, Colour (0xff17161d));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, gold);
        setColour (juce::PopupMenu::highlightedTextColourId, Colours_black());
    }
    static Colour Colours_black() { return Colour (0xff111111); }
    int getSliderThumbRadius (juce::Slider& s) override { return s.getHeight() < 40 ? 15 : 21; }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider&) override
    {
        const float cy = (float) y + (float) h * 0.5f, left = (float) x - 7.0f, right = (float) (x + w) + 7.0f;
        const float k = h < 40 ? 14.0f : 20.0f, t = k * 0.4f;
        g.setColour (Colour (0xff2b2a32));
        g.fillRoundedRectangle (left, cy - t, right - left, 2 * t, t);
        g.setGradientFill ({ goldLight, left, cy - 8, Colour (0xffd99800), left, cy + 8, false });
        g.fillRoundedRectangle (left, cy - t, pos - left, 2 * t, t);
        g.setGradientFill ({ Colour (0xffd8d8da), pos, cy - 20, Colour (0xff4a4a50), pos, cy + 20, false });
        g.fillEllipse (pos - k, cy - k, 2 * k, 2 * k);
        g.setColour (Colour (0xffcdb98a));
        g.drawEllipse (pos - k, cy - k, 2 * k, 2 * k, 1.5f);
        g.setColour (Colour (0xff8d8d92));
        g.fillEllipse (pos - k * 0.65f, cy - k * 0.65f, k * 1.3f, k * 1.3f);
    }
};

//==============================================================================
class Waveform : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr float left = 111, right = 1498, top = 231, bottom = 551, mid = 392;
    static constexpr float ox = 22, oy = 180;       // posición del componente en el diseño

    explicit Waveform (OrdProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        g.addTransform (juce::AffineTransform::translation (-ox, -oy));
        g.setColour (Colour (0xff0c0c10));
        g.fillRoundedRectangle (left, top, right - left, bottom - top, 4.0f);
        g.setColour (line.withAlpha (0.8f));
        g.drawRoundedRectangle (left, top, right - left, bottom - top, 4.0f, 1.5f);

        const char* db[] = { "0 dB", "-6 dB", "-12 dB", "-18 dB", "-24 dB", "-\xe2\x88\x9e" };
        const float ys[] = { 258, 320, 377, 430, 482, 540 };
        for (int i = 0; i < 6; ++i)
        {
            label (g, u (db[i]), { 30, ys[i] - 13, 70, 26 }, Face::Medium, 22.0f, dim);
            g.setColour (Colour (0x14ffffff));
            g.drawHorizontalLine ((int) ys[i], left, right);
        }

        const auto clip = proc.clip();
        if (clip == nullptr || proc.state() == OrdProcessor::State::Capturing)
        {
            const bool rec = proc.state() == OrdProcessor::State::Capturing;
            label (g, rec ? u ("CAPTURANDO…") : u ("ARRASTRA AQUÍ UN AUDIO"), { left, mid - 45, right - left, 40 },
                   Face::Bold, 30.0f, rec ? red : gold);
            label (g, rec ? u ("Detén la reproducción del DAW para analizar")
                          : u ("o pulsa Play en tu DAW para capturar la pista"), { left, mid + 5, right - left, 32 },
                   Face::Medium, 22.0f, dim);
            return;
        }

        const auto total = ord::numSamples (clip->audio);
        const auto& env = clip->env;
        auto xOf = [total] (int64_t s) { return left + (right - left) * (float) ((double) s / (double) total); };

        for (const auto& r : proc.regions())
        {
            const float a = xOf (r.start), b = xOf (r.end);
            g.setColour (Colour (0x66a0000c));
            g.fillRect (a, top, b - a, bottom - top);
        }

        float peak = 0.0f;
        for (float v : env.peakDb) peak = std::max (peak, juce::Decibels::decibelsToGain (v, -120.0f));
        const float scale = peak > 0 ? 140.0f / peak : 0.0f;

        juce::Path wave;
        const int columns = (int) (right - left) - 2;
        const auto frames = (int64_t) env.peakDb.size();
        for (int x = 0; x < columns; ++x)
        {
            const auto a = frames * x / columns, b = std::max (a + 1, frames * (x + 1) / columns);
            float v = -120.0f;
            for (auto f = a; f < std::min (b, frames); ++f) v = std::max (v, env.peakDb[(size_t) f]);
            const float h = std::max (1.2f, juce::Decibels::decibelsToGain (v, -120.0f) * scale);
            wave.addRectangle (left + 1.0f + (float) x, mid - h, 1.05f, 2.0f * h);
        }
        juce::ColourGradient fill (Colour (0xffd99500), 0, mid - 140, Colour (0xffd99500), 0, mid + 140, false);
        fill.addColour (0.5, goldLight);
        g.setGradientFill (fill);
        g.fillPath (wave);

        for (const auto& r : proc.regions())
        {
            const float a = xOf (r.start), b = xOf (r.end);
            const float dashes[] = { 7.0f, 5.0f };
            g.setColour (red);
            for (float x : { a, b }) g.drawDashedLine ({ x, top, x, bottom }, dashes, 2, 2.0f);
            g.drawHorizontalLine ((int) top, a, b);
            g.drawHorizontalLine ((int) bottom - 1, a, b);
            scissors (g, { (a + b) * 0.5f - 15.0f, 200.0f, 30.0f, 27.0f }, red);
        }

        const float px = juce::jlimit (left + 2, right - 2, left + (right - left) * (float) proc.playheadProportion());
        g.setColour (goldLight);
        g.fillRect (px - 2.0f, top, 4.0f, bottom - top + 6.0f);

        if (clip->isResult)
        {
            R chip (left + 12, top + 10, 330, 34);
            g.setColour (Colour (0xee17161d));
            g.fillRoundedRectangle (chip, 8.0f);
            g.setColour (gold);
            g.drawRoundedRectangle (chip, 8.0f, 1.5f);
            label (g, u ("ARRASTRA EL WAV A TU PISTA  ↗"), chip, Face::Bold, 17.0f, goldLight);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto clip = proc.clip();
        if (dragging || e.getDistanceFromDragStart() < 8 || clip == nullptr || ! clip->isResult || ! clip->file.existsAsFile())
            return;
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ clip->file.getFullPathName() }, false, this);
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    OrdProcessor& proc;
    bool dragging = false;
};

//==============================================================================
/** Menú de ajustes (engranaje). */
class SettingsPanel : public juce::Component
{
public:
    std::function<void()> onClose, onLoad, onSave;

    explicit SettingsPanel (OrdProcessor& p) : proc (p)
    {
        const char* ids[]   = { "preroll", "postroll", "minsil", "fadein", "fadeout" };
        const char* names[] = { "PRE-ROLL (ms)", "POST-ROLL (ms)", "SILENCIO MÍNIMO (ms)", "FADE IN (ms)", "FADE OUT (ms)" };
        for (int i = 0; i < 5; ++i)
        {
            auto* s = sliders.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight));
            auto* l = labels.add (new juce::Label ({}, u (names[i])));
            l->setFont (font (Face::Medium, 18.0f));
            l->setColour (juce::Label::textColourId, text);
            s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 90, 34);
            attachments.add (new juce::AudioProcessorValueTreeState::SliderAttachment (p.apvts, ids[i], *s));
            addAndMakeVisible (s);
            addAndMakeVisible (l);
        }

        detector.addItemList ({ "Medidor: RMS", "Medidor: Peak" }, 1);
        detectorAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "detector", detector);
        keep.setButtonText (u ("Mantener sincronía (silenciar sin acortar)"));
        keepAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "keeptime", keep);
        addAndMakeVisible (detector);
        addAndMakeVisible (keep);

        addButton (load,  u ("CARGAR AUDIO…"),  [this] { if (onLoad) onLoad(); });
        addButton (save,  u ("GUARDAR COMO…"),  [this] { if (onSave) onSave(); });
        addButton (arm,   u ("CAPTURAR DE NUEVO"), [this] { proc.armCapture(); if (onClose) onClose(); });
        addButton (undo,  u ("DESHACER"),  [this] { proc.undo(); });
        addButton (reset, u ("RESET"),     [this] { proc.reset(); if (onClose) onClose(); });
        addButton (close, u ("CERRAR"),    [this] { if (onClose) onClose(); });
    }

    void sync()
    {
        undo.setEnabled (proc.canUndo());
        save.setEnabled (proc.clip() != nullptr && ! proc.busy());
        load.setEnabled (! proc.busy());
        arm.setEnabled (! proc.busy());
    }

    void paint (juce::Graphics& g) override
    {
        panel (g, getLocalBounds().toFloat().reduced (1), 16, Colour (0xfa1b1a22), Colour (0xfa0e0d12), gold, violet);
        label (g, u ("CONFIGURACIÓN"), { 28, 16, 400, 34 }, Face::Bold, 24.0f, goldLight, juce::Justification::centredLeft);
    }

    void resized() override
    {
        for (int i = 0; i < sliders.size(); ++i)
        {
            labels[i]->setBounds (24, 66 + i * 50, 240, 36);
            sliders[i]->setBounds (270, 66 + i * 50, getWidth() - 298, 36);
        }
        detector.setBounds (28, 324, 220, 36);
        keep.setBounds (270, 324, getWidth() - 290, 36);
        juce::TextButton* b[] = { &load, &save, &arm, &undo, &reset, &close };
        const int w = (getWidth() - 56 - 20) / 3;
        for (int i = 0; i < 6; ++i)
            b[i]->setBounds (28 + (i % 3) * (w + 10), 382 + (i / 3) * 52, w, 42);
    }

private:
    void addButton (juce::TextButton& b, const juce::String& name, std::function<void()> fn)
    {
        b.setButtonText (name);
        b.onClick = std::move (fn);
        b.setColour (juce::TextButton::buttonColourId, Colour (0xff2a2933));
        addAndMakeVisible (b);
    }

    OrdProcessor& proc;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<juce::Label> labels;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments;
    juce::ComboBox detector;
    juce::ToggleButton keep;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> detectorAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> keepAttachment;
    juce::TextButton load, save, arm, undo, reset, close;
};

class InfoPanel : public juce::Component
{
public:
    std::function<void()> onClose;
    void paint (juce::Graphics& g) override
    {
        panel (g, getLocalBounds().toFloat().reduced (1), 16, Colour (0xfa1b1a22), Colour (0xfa0e0d12), gold, violet);
        label (g, u ("CÓMO SE USA"), { 30, 20, 400, 34 }, Face::Bold, 24.0f, goldLight, juce::Justification::centredLeft);
        g.setColour (text);
        g.setFont (font (Face::Medium, 19.0f));
        g.drawFittedText (u ("1. Arrastra un audio al plugin, o pulsa Play en el DAW y detén para capturar la pista.\n"
                             "2. Ajusta el nivel de corte y revisa las zonas rojas.\n"
                             "3. Pulsa CORTAR Y ELIMINAR.\n"
                             "4. Arrastra la forma de onda resultante a tu pista.\n\n"
                             "Un VST3 no puede modificar los clips del DAW: se crea un WAV nuevo y el original no se toca. "
                             "Resultados en Documentos / ORD CLIP GAIN.\n\nHaz clic para cerrar."),
                          30, 70, getWidth() - 60, getHeight() - 90, juce::Justification::topLeft, 14, 1.0f);
    }
    void mouseUp (const juce::MouseEvent&) override { if (onClose) onClose(); }
};

struct Preset { const char* name; float threshold, pre, post, minsil, fadeIn, fadeOut; };
const Preset presets[] = {
    { "Default Preset",  -50, 60, 120, 250, 5, 10 },
    { "Voz suave",       -60, 90, 200, 350, 8, 20 },
    { "Voz con ruido",   -38, 60, 120, 250, 8, 15 },
    { "Podcast",         -45, 80, 180, 500, 5, 15 },
    { "Cortes cerrados", -45, 25,  50, 100, 3,  6 },
};
} // namespace

//==============================================================================
class OrdEditor::Canvas : public juce::Component
{
public:
    Canvas (OrdEditor& e, OrdProcessor& p) : editor (e), proc (p), wave (p), settings (p)
    {
        setLookAndFeel (&look);
        setSize (designW, designH);
        logo   = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
        footer = juce::ImageCache::getFromMemory (BinaryData::logo_footer_png, BinaryData::logo_footer_pngSize);

        addAndMakeVisible (wave);
        wave.setBounds ((int) Waveform::ox, (int) Waveform::oy, 1492, 392);

        add (gear, { 991, 89, 50, 50 });
        gear.draw = [] (juce::Graphics& g, R r, bool over, bool)
        {
            const auto c = r.getCentre();
            juce::Path star;
            star.addStar (c, 8, 14.0f, 19.0f);
            g.setColour (over ? goldLight : text);
            g.strokePath (star, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));
            g.drawEllipse (c.x - 6, c.y - 6, 12, 12, 3.0f);
        };
        gear.onClick = [this] { showOverlay (settings, ! settings.isVisible()); };

        add (info, { 1089, 88, 50, 50 });
        info.draw = [] (juce::Graphics& g, R r, bool over, bool)
        {
            g.setColour (over ? goldLight : text);
            g.drawEllipse (r.reduced (9), 2.5f);
            label (g, "i", r, Face::Bold, 24.0f, over ? goldLight : text);
        };
        info.onClick = [this] { showOverlay (help, ! help.isVisible()); };

        add (preset, { 1171, 87, 320, 52 });
        preset.draw = [this] (juce::Graphics& g, R r, bool over, bool)
        {
            panel (g, r.reduced (1), 12, Colour (0xff15141b), Colour (0xff0d0c11), over ? gold : line, line);
            label (g, proc.apvts.state.getProperty ("preset", "Default Preset").toString(),
                   r.withTrimmedLeft (25), Face::Medium, 24.0f, text, juce::Justification::centredLeft);
            juce::Path p;
            p.startNewSubPath (r.getRight() - 40, 22);
            p.lineTo (r.getRight() - 31, 31);
            p.lineTo (r.getRight() - 22, 22);
            g.setColour (text);
            g.strokePath (p, juce::PathStrokeType (3.0f));
        };
        preset.onClick = [this] { showPresets(); };

        add (minus, { 70, 653, 68, 68 });
        add (plus,  { 482, 653, 68, 68 });
        for (auto* b : { &minus, &plus })
        {
            const bool isPlus = b == &plus;
            b->draw = [isPlus] (juce::Graphics& g, R r, bool over, bool down)
            {
                g.setGradientFill ({ Colour (down ? 0xff15141a : 0xff34333b), 0, 0, Colour (0xff121117), 0, r.getHeight(), false });
                g.fillEllipse (r.reduced (2));
                g.setColour (over ? gold : line);
                g.drawEllipse (r.reduced (2), 2.0f);
                g.setColour (text);
                g.fillRoundedRectangle (r.getCentreX() - 14, r.getCentreY() - 2.5f, 28, 5, 2);
                if (isPlus) g.fillRoundedRectangle (r.getCentreX() - 2.5f, r.getCentreY() - 14, 5, 28, 2);
            };
        }
        minus.onClick = [this] { proc.setParam ("threshold", proc.param ("threshold") - 1.0f); };
        plus.onClick  = [this] { proc.setParam ("threshold", proc.param ("threshold") + 1.0f); };

        addAndMakeVisible (value);
        value.setBounds (163, 646, 294, 80);
        value.setFont (font (Face::Bold, 54.0f));
        value.setJustificationType (juce::Justification::centred);
        value.setColour (juce::Label::textColourId, juce::Colours::white);
        value.setColour (juce::Label::textWhenEditingColourId, juce::Colours::white);
        value.setEditable (false, true);
        value.setTooltip (u ("Doble clic para escribir un valor"));
        value.onTextChange = [this]
        {
            const auto t = value.getText().replaceCharacter (',', '.').retainCharacters ("-0123456789.");
            if (t.containsAnyOf ("0123456789"))
                proc.setParam ("threshold", juce::jlimit (-90.0f, 0.0f, t.getFloatValue()));
            sync();
        };

        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (slider);
        sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "threshold", slider);
        slider.setBounds (72 - 21, 746, 473 + 42, 48);

        add (silence,  { 637, 645, 385, 88 });
        add (activity, { 637, 750, 385, 84 });
        for (int i = 0; i < 2; ++i)
        {
            auto& b = i == 0 ? silence : activity;
            b.draw = [this, i] (juce::Graphics& g, R r, bool over, bool)
            {
                const bool on = (proc.param ("mode") > 0.5f) == (i == 1);
                auto box = r.reduced (1);
                panel (g, box, box.getHeight() * 0.5f, Colour (on ? 0xffffc61a : 0xff2c2b33), Colour (on ? 0xffd99a00 : 0xff17161c),
                       on ? goldLight : (over ? gold : line), on ? goldLight : line);
                const Colour c = on ? Colour (0xff15110a) : text;
                waveIcon (g, 33, r.getCentreY(), 1.0f, c);
                label (g, i == 0 ? "Silencio" : "Actividad", { 112, 14, 260, 32 }, Face::Bold, 27.0f, c, juce::Justification::centredLeft);
                label (g, i == 0 ? u ("(Cortar lo que está por debajo)") : u ("(Cortar lo que está por encima)"),
                       { 112, 48, 268, 24 }, Face::Medium, 16.5f, c, juce::Justification::centredLeft);
            };
            b.onClick = [this, i] { proc.setParam ("mode", (float) i); editor.refresh(); };
        }

        add (cut, { 1079, 626, 420, 198 });
        cut.draw = [this] (juce::Graphics& g, R r, bool over, bool down)
        {
            const bool on = cut.isEnabled();
            auto box = r.reduced (14);
            juce::Path p;
            p.addRoundedRectangle (box, 22);
            if (on) for (int glow = 0; glow < 2; ++glow) juce::DropShadow (gold.withAlpha (over ? 1.0f : 0.85f), 18, {}).drawForPath (g, p);
            panel (g, box, 22, Colour (on ? 0xffe9aa0c : 0xff5c4a1c), Colour (on ? (down ? 0xff6e4a00 : 0xff8a5f00) : 0xff342a12),
                   on ? goldLight : Colour (0xff8a7438), on ? goldLight : Colour (0xff8a7438));
            g.setColour ((on ? goldLight : dim).withAlpha (0.6f));
            g.drawRoundedRectangle (box.reduced (8), 15, 1.5f);
            const Colour c (on ? 0xff120d05 : 0xff15120c);
            scissors (g, { 84, 52, 86, 86 }, c);
            label (g, "CORTAR", { 192, 63, 190, 48 }, Face::Bold, 43.0f, c, juce::Justification::centredLeft);
            label (g, "Y ELIMINAR", { 195, 112, 195, 28 }, Face::Bold, 23.0f, c, juce::Justification::centredLeft, 0.03f);
        };
        cut.onClick = [this] { proc.cutAndRemove(); };

        addChildComponent (settings);
        settings.setBounds (488, 170, 1020, 500);
        settings.onClose = [this] { showOverlay (settings, false); };
        settings.onLoad  = [this] { chooseFile (false); };
        settings.onSave  = [this] { chooseFile (true); };
        addChildComponent (help);
        help.setBounds (468, 200, 600, 480);
        help.onClose = [this] { showOverlay (help, false); };
    }

    ~Canvas() override { setLookAndFeel (nullptr); }

    void sync()
    {
        const auto clip = proc.clip();
        if (! value.isBeingEdited())
            value.setText (juce::String (proc.param ("threshold"), 1) + " dB", juce::dontSendNotification);
        cut.setEnabled (clip != nullptr && ! proc.busy());
        settings.sync();
        repaint();
    }

    void movePlayhead() { wave.repaint(); }

    void paint (juce::Graphics& g) override
    {
        // Marco exterior negro/morado
        g.fillAll (Colour (0xff0b0a0f));
        for (auto corner : { juce::Point<float> (0, 0), juce::Point<float> (0, 1024) })
        {
            g.setGradientFill ({ violet.withAlpha (0.55f), corner.x, corner.y,
                                 violet.withAlpha (0.0f), corner.x + 430.0f, corner.y, true });
            g.fillAll();
        }

        // Cabecera
        panel (g, { 12, 12, 1512, 150 }, 16, Colour (0xff17151e), Colour (0xff0d0c11), violet, gold);
        g.setGradientFill ({ gold.withAlpha (0.0f), 12, 161, gold, 1524, 161, false });
        g.fillRect (30, 160, 1480, 3);
        for (float x : { 1070.0f, 1112.0f })
        {
            juce::Path p;
            p.addQuadrilateral (x, 69, x + 55, 12, x + (x < 1100 ? 80 : 75), 12, x + 25, 69);
            g.setGradientFill ({ Colour (0xffffd45a), x + 70, 12, Colour (0xff7a5200), x, 69, false });
            g.fillPath (p);
        }
        juce::Path tab;
        tab.startNewSubPath (925, 160);
        tab.lineTo (985, 76);
        tab.quadraticTo (990, 69, 1002, 69);
        tab.lineTo (1522, 69);
        g.setColour (line);
        g.strokePath (tab, juce::PathStrokeType (2.0f));

        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageAt (logo, 42, 38);
        g.setColour (dim);
        g.drawLine (455, 135, 472, 44, 2.0f);
        const auto slogan = Colour (0xffc4c4cc);
        label (g, u ("DETECTA   •   CORTA   •   ELIMINA"), { 513, 61, 440, 30 }, Face::Italic, 21.5f, slogan, juce::Justification::centredLeft, 0.09f);
        label (g, u ("SILENCIOS Y ESPACIOS VACÍOS"), { 509, 93, 440, 30 }, Face::Italic, 21.5f, slogan, juce::Justification::centredLeft, 0.07f);
        g.setColour (line.brighter (0.4f));
        g.fillRect (1063, 95, 2, 37);

        // Minimizar/cerrar: un VST3 no controla la ventana del DAW, se dibujan atenuados
        g.setColour (dim);
        g.fillRect (1427, 37, 20, 3);
        g.drawLine (1475, 30, 1493, 48, 3.0f);
        g.drawLine (1493, 30, 1475, 48, 3.0f);

        // Paneles
        panel (g, { 23, 180, 1490, 392 }, 16, Colour (0xff15141b), Colour (0xff0e0d12), Colour (0xff6a6670), Colour (0xff6b4c14));
        panel (g, { 12, 168, 1512, 705 }, 18, juce::Colours::transparentBlack, juce::Colours::transparentBlack, Colour (0x885a5660), Colour (0x665a5660));

        label (g, u ("NIVEL DE CORTE (dB)"), { 110, 600, 400, 32 }, Face::Medium, 24.0f, text, juce::Justification::centred, 0.04f);
        label (g, u ("MODO DE DETECCIÓN"), { 656, 601, 360, 30 }, Face::Medium, 22.5f, text, juce::Justification::centredLeft, 0.03f);
        panel (g, { 162, 645, 296, 82 }, 16, Colour (0xff08080b), Colour (0xff121117), line.brighter (0.3f), line);
        g.setColour (line);
        g.fillRect (599, 607, 2, 243);
        g.fillRect (1051, 607, 2, 243);

        const char* ticks[] = { "-90 dB", "-60 dB", "-30 dB", "0 dB" };
        for (int i = 0; i < 4; ++i)
        {
            const float x = 72.0f + 473.0f * (float) i / 3.0f;
            g.setColour (dim);
            g.fillRect (x - 1, 792.0f, 2.0f, 9.0f);
            label (g, ticks[i], { x - 50, 806, 100, 24 }, Face::Medium, 20.0f, dim);
        }

        // Barra de estado
        panel (g, { 17, 887, 1504, 110 }, 16, Colour (0xff1a1822), Colour (0xff0d0c11), violet, gold.withAlpha (0.5f));
        juce::Path slash;
        slash.addQuadrilateral (1232, 996, 1308, 897, 1320, 897, 1244, 996);
        g.setGradientFill ({ goldLight, 1320, 897, Colour (0xff5a3c00), 1232, 996, false });
        g.fillPath (slash);
        g.drawImageAt (footer, 1338, 915);
        paintStatus (g);
    }

private:
    void paintStatus (juce::Graphics& g)
    {
        using S = OrdProcessor::State;
        const auto s = proc.state();
        const auto clip = proc.clip();
        const Colour c = s == S::Error ? red : (s == S::Ready || s == S::Done) ? Colour (0xff56d411) : gold;
        g.setColour (c);
        g.fillEllipse (52, 924, 40, 40);
        g.setColour (Colour (0xff0d0c11));
        if (s == S::Ready || s == S::Done)
        {
            juce::Path p;
            p.startNewSubPath (61, 944);
            p.lineTo (69, 952);
            p.lineTo (84, 936);
            g.strokePath (p, juce::PathStrokeType (5.5f));
        }
        else
            label (g, s == S::Error ? "!" : s == S::Capturing ? u ("●") : u ("…"), { 52, 924, 40, 40 }, Face::Bold, 24.0f, Colour (0xff0d0c11));

        g.setColour (text);
        g.setFont (font (Face::Medium, 20.0f));
        g.drawFittedText (proc.message(), 116, 920, 248, 48, juce::Justification::centredLeft, 2, 0.8f);

        g.setColour (line);
        g.fillRect (370, 925, 2, 40);
        g.setColour (gold);
        g.fillRect (786, 925, 2, 40);
        waveIcon (g, 453, 945, 0.55f, dim);
        label (g, clip != nullptr ? "Audio: Reconocido" : "Audio: No detectado", { 496, 930, 280, 30 },
               Face::Medium, 20.0f, text, juce::Justification::centredLeft);

        g.setColour (dim);
        g.drawRoundedRectangle (860, 935, 24, 28, 3, 2.5f);
        g.fillRect (855, 930, 34, 3);
        g.fillRect (865, 925, 14, 3);
        for (float x : { 868.0f, 876.0f }) g.fillRect (x, 941.0f, 2.0f, 16.0f);

        const bool done = clip != nullptr && clip->isResult;
        const int n = done ? clip->spacesRemoved : (int) proc.regions().size();
        label (g, (done ? "Espacios eliminados: " : "Espacios detectados: ") + juce::String (n), { 916, 930, 300, 30 },
               Face::Medium, 20.0f, text, juce::Justification::centredLeft);
    }

    void add (juce::Component& c, juce::Rectangle<int> r) { addAndMakeVisible (c); c.setBounds (r); }

    void showOverlay (juce::Component& c, bool show)
    {
        settings.setVisible (false);
        help.setVisible (false);
        c.setVisible (show);
        if (show) { settings.sync(); c.toFront (false); }
    }

    void showPresets()
    {
        juce::PopupMenu m;
        for (int i = 0; i < (int) std::size (presets); ++i) m.addItem (i + 1, presets[i].name);
        juce::Component::SafePointer<Canvas> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (preset).withParentComponent (this), [safe] (int id)
        {
            if (safe == nullptr || id <= 0) return;
            const auto& p = presets[id - 1];
            auto& pr = safe->proc;
            pr.apvts.state.setProperty ("preset", juce::String (p.name), nullptr);
            pr.setParam ("threshold", p.threshold);
            pr.setParam ("preroll", p.pre);
            pr.setParam ("postroll", p.post);
            pr.setParam ("minsil", p.minsil);
            pr.setParam ("fadein", p.fadeIn);
            pr.setParam ("fadeout", p.fadeOut);
            safe->editor.refresh();
        });
    }

    void chooseFile (bool saving)
    {
        chooser = std::make_unique<juce::FileChooser> (saving ? "Guardar WAV" : "Cargar audio",
                                                       proc.outputFolder(), saving ? "*.wav" : "*.wav;*.aif;*.aiff;*.flac");
        const int chooserFlags = saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                 : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
        juce::Component::SafePointer<Canvas> safe (this);
        chooser->launchAsync (chooserFlags, [safe, saving] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (safe == nullptr || f == juce::File()) return;
            if (! saving) safe->proc.loadFile (f);
            else if (! safe->proc.saveCopy (f.withFileExtension ("wav")))
                juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                             "ORD CLIP GAIN", "No se pudo guardar el archivo.");
        });
    }

    OrdEditor& editor;
    OrdProcessor& proc;
    SliderLook look;
    juce::Image logo, footer;
    Waveform wave;
    Hit gear { "Ajustes" }, info { "Ayuda" }, preset { "Preset" }, minus { "Bajar nivel" }, plus { "Subir nivel" },
        silence { "Silencio" }, activity { "Actividad" }, cut { "Cortar y eliminar" };
    juce::Label value;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
    SettingsPanel settings;
    InfoPanel help;
    juce::TooltipWindow tooltips { this };
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
OrdEditor::OrdEditor (OrdProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    canvas = std::make_unique<Canvas> (*this, p);
    addAndMakeVisible (*canvas);
    setResizable (true, true);
    setResizeLimits (768, 512, 1536, 1024);
    getConstrainer()->setFixedAspectRatio ((double) designW / designH);
    setSize (960, 640);
    processor.addChangeListener (this);
    last = processor.settings();
    processor.reanalyse();
    refresh();
    startTimerHz (30);
}

OrdEditor::~OrdEditor() { processor.removeChangeListener (this); }

void OrdEditor::resized()
{
    if (canvas != nullptr)
        canvas->setTransform (juce::AffineTransform::scale ((float) getWidth() / designW));
}

void OrdEditor::refresh() { canvas->sync(); }

void OrdEditor::timerCallback()
{
    const auto s = processor.settings();     // cubre slider, ajustes y automatización del DAW
    if (s.thresholdDb != last.thresholdDb || s.mode != last.mode || s.detector != last.detector
        || s.preRollMs != last.preRollMs || s.postRollMs != last.postRollMs || s.minSilenceMs != last.minSilenceMs)
    {
        last = s;
        processor.reanalyse();
        refresh();
    }
    const double head = processor.playheadProportion();
    if (head != lastPlayhead) { lastPlayhead = head; canvas->movePlayhead(); }
}

bool OrdEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac");
}

void OrdEditor::filesDropped (const juce::StringArray& files, int, int)
{
    const auto current = processor.clip();
    const juce::File f (files[0]);
    if (current == nullptr || current->file != f)      // ignora soltar el propio resultado
        processor.loadFile (f);
}
