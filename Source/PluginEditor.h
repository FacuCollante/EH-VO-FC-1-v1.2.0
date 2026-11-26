#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

// Coordenadas en píxeles de la foto original (768 x 1165).
// Si cambiás la imagen, solo hay que ajustar estas constantes.
namespace layout
{
    constexpr float imgW = 768.0f, imgH = 1165.0f;

    // tamaño de la ventana (ancho en píxeles; el alto sale de la proporción de la foto)
    constexpr int minW = 384, defaultW = 500, maxW = 1152;

    constexpr float knobY[4]    = { 355.0f, 355.0f, 355.0f, 355.5f };
    constexpr float knobX[4]    = { 279.0f, 350.0f, 419.5f, 491.0f };  // E.LEVEL, EQ, RATE, DEPTH
    constexpr float capRadius   = 22.5f;   // parte de la perilla que gira
    constexpr float hitRadius   = 31.0f;   // zona donde se agarra con el mouse
    constexpr float maxAngleDeg = 155.0f;  // recorrido: -155° (MIN) .. +155° (MAX)

    constexpr float ledX = 384.0f, ledY = 307.5f, ledR = 6.5f;

    // pedal de pie (zona negra grande)
    constexpr float padX = 249.0f, padY = 624.0f, padW = 271.0f, padH = 174.0f, padCorner = 12.0f;

    // barra de presets en dos filas, sobre la madera libre abajo a la izquierda
    //   [<]  [ nombre ]  [>]
    //   [ SAVE ]    [ LOAD ]
    constexpr float barX = 24.0f, barY = 884.0f, barW = 356.0f, barH = 124.0f;
    constexpr float barPad = 8.0f, rowH = 50.0f, arrowW = 54.0f;
}

// Perilla que gira solo la "tapa" plateada de la foto, no el cuerpo negro.
class PedalKnob : public juce::Slider
{
public:
    explicit PedalKnob (juce::Image capImage) : cap (std::move (capImage))
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setMouseDragSensitivity (200);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const float frac = layout::capRadius / layout::hitRadius;
        const auto area = b.withSizeKeepingCentre (b.getWidth() * frac, b.getHeight() * frac);

        const float prop  = (float) valueToProportionOfLength (getValue());
        const float angle = juce::degreesToRadians (-layout::maxAngleDeg + prop * 2.0f * layout::maxAngleDeg);

        juce::Path clip;
        clip.addEllipse (area);

        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (clip);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

        const auto t = juce::AffineTransform::scale (area.getWidth()  / (float) cap.getWidth(),
                                                     area.getHeight() / (float) cap.getHeight())
                           .translated (area.getX(), area.getY())
                           .rotated (angle, area.getCentreX(), area.getCentreY());
        g.drawImageTransformed (cap, t, false);
    }

private:
    juce::Image cap;
};

// Pedal de pie: la zona negra grande de la foto, invisible salvo al presionarla.
class FootswitchButton : public juce::ToggleButton
{
public:
    FootswitchButton() { setClickingTogglesState (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void paintButton (juce::Graphics& g, bool /*over*/, bool down) override
    {
        if (down)
        {
            g.setColour (juce::Colours::black.withAlpha (0.28f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), layout::padCorner * (getWidth() / layout::padW));
        }
    }
};

// Estilo de los botones de la barra de presets (display negro con texto amarillo Boss)
class PedalLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static inline const juce::Colour yellow { 0xfff2e41c };

    void drawButtonBackground (juce::Graphics& g, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool highlighted, bool down) override;
};

class FC1Editor : public juce::AudioProcessorEditor,
                  private juce::ChangeListener,
                  private juce::Timer
{
public:
    explicit FC1Editor (FC1Processor&);
    ~FC1Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    void timerCallback() override;

    void showLoadMenu();
    void showSaveDialog();
    void showLoadFileChooser();

    juce::Rectangle<int> scaled (float x, float y, float w, float h) const;

    FC1Processor& proc;
    juce::Image bg;
    PedalLookAndFeel laf;

    PedalKnob level, eq, rate, depth;
    FootswitchButton footswitch;

    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, loadButton { "LOAD" };

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAtt> levelAtt, eqAtt, rateAtt, depthAtt;
    std::unique_ptr<ButtonAtt> footAtt;

    std::unique_ptr<juce::FileChooser> chooser;
    bool lastActive = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FC1Editor)
};
