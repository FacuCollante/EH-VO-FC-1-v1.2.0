#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout FC1Processor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "elevel", 1 }, "E.Level",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "eq", 1 }, "EQ (Lo-Hi)",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));

    {
        NormalisableRange<float> rateRange (fc1::tuning::rateMinHz, fc1::tuning::rateMaxHz, 0.001f);
        rateRange.setSkewForCentre (fc1::tuning::rateCentreHz);
        params.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { "rate", 1 }, "Rate", rateRange, fc1::tuning::rateCentreHz,
            AudioParameterFloatAttributes().withLabel ("Hz")));
    }

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "depth", 1 }, "Depth",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "active", 1 }, "Effect On", true));

    return { params.begin(), params.end() };
}

FC1Processor::FC1Processor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EHVO_FC1", createLayout())
{
    levelParam  = apvts.getRawParameterValue ("elevel");
    eqParam     = apvts.getRawParameterValue ("eq");
    rateParam   = apvts.getRawParameterValue ("rate");
    depthParam  = apvts.getRawParameterValue ("depth");
    activeParam = apvts.getRawParameterValue ("active");

    apvts.state.setProperty ("presetName", "Clasico CH-1", nullptr);
}

bool FC1Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void FC1Processor::prepareToPlay (double sampleRate, int)
{
    chorus.prepare (sampleRate);

    auto init = [sampleRate] (juce::SmoothedValue<float>& sm, float value, double seconds)
    {
        sm.reset (sampleRate, seconds);
        sm.setCurrentAndTargetValue (value);
    };

    init (levelSm,  levelParam->load(),  0.03);
    init (eqSm,     eqParam->load(),     0.03);
    init (rateSm,   rateParam->load(),   0.05);
    init (depthSm,  depthParam->load(),  0.03);
    init (activeSm, activeParam->load() > 0.5f ? 1.0f : 0.0f, 0.01);
}

void FC1Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numChannels == 0)
        return;

    levelSm.setTargetValue  (levelParam->load());
    eqSm.setTargetValue     (eqParam->load());
    rateSm.setTargetValue   (rateParam->load());
    depthSm.setTargetValue  (depthParam->load());
    activeSm.setTargetValue (activeParam->load() > 0.5f ? 1.0f : 0.0f);

    auto* left  = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    // El CH-1 es mono (salida A): se suma la entrada y se entrega la misma señal en L/R.
    // El efecto sigue corriendo aunque esté apagado para que no haya clics al activarlo.
    for (int i = 0; i < numSamples; ++i)
    {
        const float in = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];

        const float wet = chorus.process (in,
                                          rateSm.getNextValue(),
                                          depthSm.getNextValue(),
                                          eqSm.getNextValue(),
                                          levelSm.getNextValue());

        const float out = in + wet * activeSm.getNextValue();

        left[i] = out;
        if (right != nullptr)
            right[i] = out;
    }
}

juce::AudioProcessorEditor* FC1Processor::createEditor()
{
    return new FC1Editor (*this);
}

void FC1Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = std::unique_ptr<juce::XmlElement> (state.createXml()))
        copyXmlToBinary (*xml, destData);
}

void FC1Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = std::unique_ptr<juce::XmlElement> (getXmlFromBinary (data, sizeInBytes)))
        if (xml->hasTagName (apvts.state.getType().toString()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FC1Processor();
}
