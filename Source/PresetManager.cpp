#include "PresetManager.h"

static const char* kExt = ".ehvo";

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s) {}

const std::vector<PresetManager::Factory>& PresetManager::factoryPresets()
{
    static const std::vector<Factory> presets
    {
        { "Clasico CH-1",   0.50f, 0.50f, 1.50f, 0.50f },
        { "Sutil",          0.35f, 0.50f, 0.80f, 0.25f },
        { "Lento y ancho",  0.60f, 0.40f, 0.40f, 0.80f },
        { "Fast Chorus",    0.50f, 0.55f, 7.00f, 0.45f },
        { "Brillante",      0.55f, 0.85f, 2.50f, 0.50f },
        { "Oscuro",         0.60f, 0.15f, 1.00f, 0.60f },
    };
    return presets;
}

juce::File PresetManager::getPresetsFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("EH VO")
                   .getChildFile ("FC-1")
                   .getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

juce::StringArray PresetManager::getFactoryNames() const
{
    juce::StringArray names;
    for (auto& p : factoryPresets())
        names.add (p.name);
    return names;
}

juce::StringArray PresetManager::getUserNames() const
{
    juce::StringArray names;
    auto files = getPresetsFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExt);
    for (auto& f : files)
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

juce::StringArray PresetManager::getAllNames() const
{
    auto all = getFactoryNames();
    for (auto& n : getUserNames())
        if (! all.contains (n))
            all.add (n);
    return all;
}

juce::String PresetManager::getCurrentName() const
{
    return apvts.state.getProperty ("presetName", "Sin nombre").toString();
}

void PresetManager::setParam (const juce::String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

bool PresetManager::saveUserPreset (const juce::String& rawName)
{
    const auto name = rawName.trim();
    if (name.isEmpty())
        return false;

    apvts.state.setProperty ("presetName", name, nullptr);

    auto file = getPresetsFolder().getChildFile (juce::File::createLegalFileName (name) + kExt);
    std::unique_ptr<juce::XmlElement> xml (apvts.copyState().createXml());

    if (xml == nullptr || ! file.replaceWithText (xml->toString()))
        return false;

    sendChangeMessage();
    return true;
}

bool PresetManager::loadFromFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    std::unique_ptr<juce::XmlElement> xml (juce::XmlDocument::parse (file));

    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType().toString()))
        return false;

    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    apvts.state.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);

    sendChangeMessage();
    return true;
}

bool PresetManager::loadByName (const juce::String& name)
{
    // primero los del usuario (permite sobreescribir un nombre de fábrica)
    auto file = getPresetsFolder().getChildFile (juce::File::createLegalFileName (name) + kExt);
    if (file.existsAsFile())
        return loadFromFile (file);

    for (auto& p : factoryPresets())
    {
        if (name == p.name)
        {
            setParam ("elevel", p.level);
            setParam ("eq",     p.eq);
            setParam ("rate",   p.rate);
            setParam ("depth",  p.depth);
            apvts.state.setProperty ("presetName", name, nullptr);
            sendChangeMessage();
            return true;
        }
    }
    return false;
}

void PresetManager::step (int direction)
{
    const auto all = getAllNames();
    if (all.isEmpty())
        return;

    int idx = all.indexOf (getCurrentName());
    idx = (idx < 0) ? 0 : (idx + direction + all.size()) % all.size();
    loadByName (all[idx]);
}

void PresetManager::loadNext()     { step (+1); }
void PresetManager::loadPrevious() { step (-1); }
