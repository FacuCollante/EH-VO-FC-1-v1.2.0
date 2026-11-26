#include "PluginEditor.h"
#include <BinaryData.h>

//==============================================================================
// Estilo de botones

void PedalLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                             bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float corner = r.getHeight() * 0.22f;

    auto fill = juce::Colour (0xff1b1b1b);
    if (highlighted) fill = fill.brighter (0.12f);
    if (down)        fill = fill.brighter (0.25f);

    g.setColour (fill);
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colour (0xff3d3d3d));
    g.drawRoundedRectangle (r, corner, 1.2f);
}

void PedalLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const auto r = b.getLocalBounds().toFloat();
    g.setColour (down ? yellow.brighter (0.4f) : yellow);

    const auto text = b.getButtonText();
    if (text == "<" || text == ">")
    {
        const auto c = r.getCentre();
        const float s = r.getHeight() * 0.20f;
        juce::Path p;
        if (text == "<") p.addTriangle (c.x + s, c.y - s * 1.4f, c.x + s, c.y + s * 1.4f, c.x - s, c.y);
        else             p.addTriangle (c.x - s, c.y - s * 1.4f, c.x - s, c.y + s * 1.4f, c.x + s, c.y);
        g.fillPath (p);
    }
    else
    {
        g.setFont (juce::Font (juce::FontOptions (r.getHeight() * 0.40f, juce::Font::bold)));
        g.drawText (text, b.getLocalBounds(), juce::Justification::centred, false);
    }
}

//==============================================================================
static juce::Image loadBackground()
{
    return juce::ImageCache::getFromMemory (BinaryData::INTERFAZ_EH_VO_png,
                                            BinaryData::INTERFAZ_EH_VO_pngSize);
}

// Recorta la tapa con precisión de subpíxel y la amplía x4 para que gire suave.
static juce::Image makeCap (const juce::Image& img, int index)
{
    constexpr float oversample = 4.0f;
    const float r = layout::capRadius;
    const int size = juce::roundToInt (2.0f * r * oversample);

    juce::Image cap (juce::Image::ARGB, size, size, true);
    {   // el Graphics tiene que destruirse antes de usar la imagen (Direct2D en Windows)
        juce::Graphics g (cap);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageTransformed (img, juce::AffineTransform::translation (r - layout::knobX[index],
                                                                         r - layout::knobY[index])
                                         .scaled (oversample));
    }

    return cap;
}

FC1Editor::FC1Editor (FC1Processor& p)
    : juce::AudioProcessorEditor (&p),
      proc (p),
      bg (loadBackground()),
      level (makeCap (bg, 0)),
      eq    (makeCap (bg, 1)),
      rate  (makeCap (bg, 2)),
      depth (makeCap (bg, 3))
{
    for (auto* k : { &level, &eq, &rate, &depth })
        addAndMakeVisible (k);

    addAndMakeVisible (footswitch);

    for (auto* b : { &prevButton, &nextButton, &saveButton, &loadButton })
    {
        b->setLookAndFeel (&laf);
        addAndMakeVisible (b);
    }

    levelAtt = std::make_unique<SliderAtt> (proc.apvts, "elevel", level);
    eqAtt    = std::make_unique<SliderAtt> (proc.apvts, "eq",     eq);
    rateAtt  = std::make_unique<SliderAtt> (proc.apvts, "rate",   rate);
    depthAtt = std::make_unique<SliderAtt> (proc.apvts, "depth",  depth);
    footAtt  = std::make_unique<ButtonAtt> (proc.apvts, "active", footswitch);

    level.setDoubleClickReturnValue (true, 0.5);
    eq.setDoubleClickReturnValue    (true, 0.5);
    rate.setDoubleClickReturnValue  (true, fc1::tuning::rateCentreHz);
    depth.setDoubleClickReturnValue (true, 0.5);

    level.setTooltip ("E.LEVEL");
    eq.setTooltip    ("EQ");
    rate.setTooltip  ("RATE");
    depth.setTooltip ("DEPTH");

    prevButton.onClick = [this] { proc.presets.loadPrevious(); };
    nextButton.onClick = [this] { proc.presets.loadNext(); };
    saveButton.onClick = [this] { showSaveDialog(); };
    loadButton.onClick = [this] { showLoadMenu(); };

    proc.presets.addChangeListener (this);

    // Ventana proporcional a la foto, redimensionable manteniendo la relación de aspecto
    setResizable (true, true);
    setResizeLimits (layout::minW, (int) (layout::minW * layout::imgH / layout::imgW),
                     layout::maxW, (int) (layout::maxW * layout::imgH / layout::imgW));
    getConstrainer()->setFixedAspectRatio ((double) layout::imgW / (double) layout::imgH);
    setSize (layout::defaultW, (int) (layout::defaultW * layout::imgH / layout::imgW));

    lastActive = proc.apvts.getRawParameterValue ("active")->load() > 0.5f;
    startTimerHz (20);
}

FC1Editor::~FC1Editor()
{
    stopTimer();
    proc.presets.removeChangeListener (this);
    for (auto* b : { &prevButton, &nextButton, &saveButton, &loadButton })
        b->setLookAndFeel (nullptr);
}

juce::Rectangle<int> FC1Editor::scaled (float x, float y, float w, float h) const
{
    const float s = (float) getWidth() / layout::imgW;
    return juce::Rectangle<float> (x * s, y * s, w * s, h * s).toNearestInt();
}

void FC1Editor::resized()
{
    int i = 0;
    for (auto* k : { &level, &eq, &rate, &depth })
    {
        const float r = layout::hitRadius;
        k->setBounds (scaled (layout::knobX[i] - r, layout::knobY[i] - r, 2 * r, 2 * r));
        ++i;
    }

    footswitch.setBounds (scaled (layout::padX, layout::padY, layout::padW, layout::padH));

    // Barra de presets en dos filas
    using namespace layout;
    const float row1 = barY + barPad, row2 = row1 + rowH + barPad;
    const float inner = barW - 2 * barPad, half = (inner - barPad) * 0.5f;

    prevButton.setBounds (scaled (barX + barPad, row1, arrowW, rowH));
    nextButton.setBounds (scaled (barX + barW - barPad - arrowW, row1, arrowW, rowH));
    saveButton.setBounds (scaled (barX + barPad, row2, half, rowH));
    loadButton.setBounds (scaled (barX + 2 * barPad + half, row2, half, rowH));
}

void FC1Editor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float s = bounds.getWidth() / layout::imgW;

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (bg, bounds, juce::RectanglePlacement::stretchToFit);

    // Chapa negra de la barra de presets
    {
        const auto plate = juce::Rectangle<float> (layout::barX * s, layout::barY * s,
                                                   layout::barW * s, layout::barH * s);
        g.setColour (juce::Colour (0xff0c0c0c));
        g.fillRoundedRectangle (plate, 10.0f * s);
        g.setColour (juce::Colour (0xff2e2e2e));
        g.drawRoundedRectangle (plate.reduced (1.0f), 10.0f * s, 1.5f);

        // Nombre del preset, en el hueco entre "<" y ">"
        const float side = layout::arrowW + 2 * layout::barPad;
        const auto nameArea = juce::Rectangle<float> (layout::barX + side, layout::barY + layout::barPad,
                                                      layout::barW - 2 * side, layout::rowH) * s;
        g.setColour (juce::Colour (0xff151515));
        g.fillRoundedRectangle (nameArea, 6.0f * s);

        g.setColour (PedalLookAndFeel::yellow);
        g.setFont (juce::Font (juce::FontOptions (nameArea.getHeight() * 0.50f, juce::Font::bold)));
        g.drawText (proc.presets.getCurrentName(), nameArea.reduced (6.0f * s, 0.0f),
                    juce::Justification::centred, true);
    }

    // LED CHECK: la foto lo trae encendido; se apaga encima cuando el efecto está en bypass
    if (! lastActive)
    {
        const auto led = juce::Rectangle<float> (layout::ledX - layout::ledR, layout::ledY - layout::ledR,
                                                 2 * layout::ledR, 2 * layout::ledR) * s;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a1212), led.getCentreX(), led.getCentreY(),
                                                 juce::Colour (0xff160505), led.getX(), led.getY(), true));
        g.fillEllipse (led);
    }
}

void FC1Editor::timerCallback()
{
    const bool active = proc.apvts.getRawParameterValue ("active")->load() > 0.5f;
    if (active != lastActive)
    {
        lastActive = active;
        repaint();
    }
}

//==============================================================================
void FC1Editor::showLoadMenu()
{
    const auto factory = proc.presets.getFactoryNames();
    const auto user    = proc.presets.getUserNames();

    juce::PopupMenu m;
    m.addSectionHeader ("De fabrica");
    for (int i = 0; i < factory.size(); ++i)
        m.addItem (100 + i, factory[i], true, factory[i] == proc.presets.getCurrentName());

    m.addSeparator();
    m.addSectionHeader ("Mis presets");
    if (user.isEmpty())
        m.addItem (-1, "(vacio)", false);
    for (int i = 0; i < user.size(); ++i)
        m.addItem (1000 + i, user[i], true, user[i] == proc.presets.getCurrentName());

    m.addSeparator();
    m.addItem (1, "Cargar desde archivo...");
    m.addItem (2, "Abrir carpeta de presets");

    juce::Component::SafePointer<FC1Editor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&loadButton),
                     [safe, factory, user] (int result)
                     {
                         if (safe == nullptr || result <= 0)
                             return;

                         if (result == 1)       safe->showLoadFileChooser();
                         else if (result == 2)  PresetManager::getPresetsFolder().startAsProcess();
                         else if (result >= 1000) safe->proc.presets.loadByName (user[result - 1000]);
                         else                   safe->proc.presets.loadByName (factory[result - 100]);
                     });
}

void FC1Editor::showSaveDialog()
{
    auto* w = new juce::AlertWindow ("Guardar preset", "Nombre del preset:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.getCurrentName());
    w->addButton ("Guardar",  1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<FC1Editor> safe (this);
    w->enterModalState (true,
                        juce::ModalCallbackFunction::create ([safe, w] (int result)
                        {
                            if (result == 1 && safe != nullptr)
                                safe->proc.presets.saveUserPreset (w->getTextEditorContents ("name"));
                        }),
                        true);
}

void FC1Editor::showLoadFileChooser()
{
    chooser = std::make_unique<juce::FileChooser> ("Cargar preset",
                                                   PresetManager::getPresetsFolder(), "*.ehvo");

    juce::Component::SafePointer<FC1Editor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe != nullptr && fc.getResult().existsAsFile())
                                  safe->proc.presets.loadFromFile (fc.getResult());
                          });
}
