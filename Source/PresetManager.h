#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Guarda y carga presets como archivos .ehvo (XML) en la carpeta de usuario:
//   Windows: %APPDATA%\EH VO\FC-1\Presets
//   macOS:   ~/Library/EH VO/FC-1/Presets
// Incluye algunos presets de fábrica definidos en código.
class PresetManager : public juce::ChangeBroadcaster
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& apvtsToUse);

    static juce::File getPresetsFolder();

    juce::StringArray getFactoryNames() const;
    juce::StringArray getUserNames() const;
    juce::StringArray getAllNames() const;

    juce::String getCurrentName() const;

    bool saveUserPreset (const juce::String& name);
    bool loadByName (const juce::String& name);
    bool loadFromFile (const juce::File& file);
    void loadNext();
    void loadPrevious();

private:
    struct Factory { const char* name; float level, eq, rate, depth; };
    static const std::vector<Factory>& factoryPresets();

    void setParam (const juce::String& id, float realValue);
    void step (int direction);

    juce::AudioProcessorValueTreeState& apvts;
};
