#include "PluginProcessor.h"
#include "PluginEditor.h"

GrungeBoxAudioProcessor::GrungeBoxAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withOutput("Master",       juce::AudioChannelSet::stereo(), true)
          .withOutput("Kick Out",     juce::AudioChannelSet::stereo(), true)
          .withOutput("Snare Out",    juce::AudioChannelSet::stereo(), true)
          .withOutput("Hats Out",     juce::AudioChannelSet::stereo(), true)
          .withOutput("Perc & FX",    juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "GrungeBoxState", GrungeParams::createParameterLayout()),
      presetManager(apvts)
{
    formatManager.registerBasicFormats(); // WAV, AIFF и др.

    for (int i = 0; i < GrungeParams::NumPads; ++i)
    {
        auto& ptrs = padPtrs[static_cast<size_t>(i)];
        ptrs.tune   = apvts.getRawParameterValue(GrungeParams::padParamId(i, "tune"));
        ptrs.decay  = apvts.getRawParameterValue(GrungeParams::padParamId(i, "decay"));
        ptrs.punch  = apvts.getRawParameterValue(GrungeParams::padParamId(i, "punch"));
        ptrs.tone   = apvts.getRawParameterValue(GrungeParams::padParamId(i, "tone"));
        ptrs.drive  = apvts.getRawParameterValue(GrungeParams::padParamId(i, "drive"));
        ptrs.blend  = apvts.getRawParameterValue(GrungeParams::padParamId(i, "blend"));
        ptrs.pan    = apvts.getRawParameterValue(GrungeParams::padParamId(i, "pan"));
        ptrs.volume = apvts.getRawParameterValue(GrungeParams::padParamId(i, "volume"));
        ptrs.mute   = apvts.getRawParameterValue(GrungeParams::padParamId(i, "mute"));
        ptrs.solo   = apvts.getRawParameterValue(GrungeParams::padParamId(i, "solo"));

        uiTriggerVel[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
    }

    mTransAtk   = apvts.getRawParameterValue(GrungeParams::Master::TransientAttack);
    mTransSus   = apvts.getRawParameterValue(GrungeParams::Master::TransientSustain);
    mDrive      = apvts.getRawParameterValue(GrungeParams::Master::Drive);
    mCompThresh = apvts.getRawParameterValue(GrungeParams::Master::CompThreshold);
    mCompRatio  = apvts.getRawParameterValue(GrungeParams::Master::CompRatio);
    mCompMakeup = apvts.getRawParameterValue(GrungeParams::Master::CompMakeup);
    mSoftClip   = apvts.getRawParameterValue(GrungeParams::Master::SoftClip);
    mOutGain    = apvts.getRawParameterValue(GrungeParams::Master::OutputGain);

    for (auto& s : scopeBuffer)
        s.store(0.0f, std::memory_order_relaxed);
}

void GrungeBoxAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    for (int i = 0; i < GrungeParams::NumPads; ++i)
        voices[static_cast<size_t>(i)].prepare(sampleRate, i);

    masterDSP.prepare(sampleRate);
}

void GrungeBoxAudioProcessor::releaseResources()
{
    for (auto& v : voices)
        v.reset();
}

bool GrungeBoxAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // Главная шина обязана быть стерео
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // Дополнительные шины (Multi-Out) могут быть стерео или отключены
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& set = layouts.outputBuses[i];
        if (!set.isDisabled() && set != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void GrungeBoxAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();

    // Обработка триггеров из UI (lock-free)
    for (int i = 0; i < GrungeParams::NumPads; ++i)
    {
        const float vel = uiTriggerVel[static_cast<size_t>(i)].exchange(0.0f, std::memory_order_acquire);
        if (vel > 0.0f)
        {
            voices[static_cast<size_t>(i)].trigger(vel);
            if (i == GrungeParams::ClosedHat)
                voices[GrungeParams::OpenHat].choke();
        }
    }

    // Проверка режима Solo
    bool anySolo = false;
    for (int i = 0; i < GrungeParams::NumPads; ++i)
    {
        if (padPtrs[static_cast<size_t>(i)].solo->load(std::memory_order_relaxed) > 0.5f)
        {
            anySolo = true;
            break;
        }
    }

    // Снимок параметров всех 8 пэдов на текущий блок
    std::array<DrumPadVoice::Params, GrungeParams::NumPads> vp;
    for (int i = 0; i < GrungeParams::NumPads; ++i)
    {
        const auto& ptr = padPtrs[static_cast<size_t>(i)];
        const bool isMuted = ptr.mute->load(std::memory_order_relaxed) > 0.5f;
        const bool isSolo  = ptr.solo->load(std::memory_order_relaxed) > 0.5f;

        vp[static_cast<size_t>(i)] = {
            ptr.tune->load(std::memory_order_relaxed),
            ptr.decay->load(std::memory_order_relaxed),
            ptr.punch->load(std::memory_order_relaxed),
            ptr.tone->load(std::memory_order_relaxed),
            ptr.drive->load(std::memory_order_relaxed),
            ptr.blend->load(std::memory_order_relaxed),
            ptr.pan->load(std::memory_order_relaxed),
            ptr.volume->load(std::memory_order_relaxed),
            anySolo ? !isSolo : isMuted
        };
    }

    const MasterBusDSP::Params mp {
        mTransAtk->load(std::memory_order_relaxed),
        mTransSus->load(std::memory_order_relaxed),
        mDrive->load(std::memory_order_relaxed),
        mCompThresh->load(std::memory_order_relaxed),
        mCompRatio->load(std::memory_order_relaxed),
        mCompMakeup->load(std::memory_order_relaxed),
        mSoftClip->load(std::memory_order_relaxed) > 0.5f,
        mOutGain->load(std::memory_order_relaxed)
    };

    auto masterBus = getBusBuffer(buffer, false, 0);
    auto* masterL = masterBus.getWritePointer(0);
    auto* masterR = masterBus.getWritePointer(1);

    // Кэшируем указатели на Multi-Out шины (если активированы в FL Studio)
    std::array<float*, 5> auxL { nullptr, nullptr, nullptr, nullptr, nullptr };
    std::array<float*, 5> auxR { nullptr, nullptr, nullptr, nullptr, nullptr };
    for (int b = 1; b < getBusCount(false) && b < 5; ++b)
    {
        if (getBus(false, b)->isEnabled())
        {
            auto busBuf = getBusBuffer(buffer, false, b);
            if (busBuf.getNumChannels() >= 2)
            {
                auxL[static_cast<size_t>(b)] = busBuf.getWritePointer(0);
                auxR[static_cast<size_t>(b)] = busBuf.getWritePointer(1);
            }
        }
    }

    auto midiIt = midiMessages.cbegin();
    float blockPeakL = 0.0f;
    float blockPeakR = 0.0f;
    int writePos = scopeWritePos.load(std::memory_order_relaxed);

    for (int s = 0; s < numSamples; ++s)
    {
        // Точный по сэмплам разбор MIDI (Sample-Accurate Timing)
        while (midiIt != midiMessages.cend() && (*midiIt).samplePosition <= s)
        {
            const auto msg = (*midiIt).getMessage();
            if (msg.isNoteOn())
            {
                const int padIdx = msg.getNoteNumber() - GrungeParams::BaseMidiNote;
                if (padIdx >= 0 && padIdx < GrungeParams::NumPads)
                {
                    voices[static_cast<size_t>(padIdx)].trigger(msg.getFloatVelocity());

                    // Choke-группа: Closed Hat глушит Open Hat
                    if (padIdx == GrungeParams::ClosedHat)
                        voices[GrungeParams::OpenHat].choke();
                }
            }
            ++midiIt;
        }

        float sumL = 0.0f;
        float sumR = 0.0f;

        for (int p = 0; p < GrungeParams::NumPads; ++p)
        {
            float pL = 0.0f, pR = 0.0f;
            voices[static_cast<size_t>(p)].renderSample(vp[static_cast<size_t>(p)], pL, pR);

            sumL += pL;
            sumR += pR;

            // Отправка на индивидуальный выход микшера (Multi-Out)
            const int busIdx = GrungeParams::Pads[static_cast<size_t>(p)].outputBusIndex;
            if (auxL[static_cast<size_t>(busIdx)] != nullptr)
            {
                auxL[static_cast<size_t>(busIdx)][s] += pL;
                auxR[static_cast<size_t>(busIdx)][s] += pR;
            }
        }

        // Мастер-обработка
        masterDSP.processSample(sumL, sumR, mp);

        masterL[s] = sumL;
        masterR[s] = sumR;

        blockPeakL = std::max(blockPeakL, std::abs(sumL));
        blockPeakR = std::max(blockPeakR, std::abs(sumR));

        // Запись в кольцевой буфер осциллографа (прореживание 2:1 для читаемой волны)
        if ((s & 1) == 0)
        {
            scopeBuffer[static_cast<size_t>(writePos)].store(0.5f * (sumL + sumR), std::memory_order_relaxed);
            writePos = (writePos + 1) % ScopeSize;
        }
    }

    scopeWritePos.store(writePos, std::memory_order_relaxed);
    peakL.store(blockPeakL, std::memory_order_relaxed);
    peakR.store(blockPeakR, std::memory_order_relaxed);

    // Плавное затухание подсветки пэдов
    for (auto& v : voices)
        v.decayHitVisual(0.88f);
}

void GrungeBoxAudioProcessor::triggerPadFromUI(int padIndex, float velocity) noexcept
{
    if (padIndex >= 0 && padIndex < GrungeParams::NumPads)
        uiTriggerVel[static_cast<size_t>(padIndex)].store(velocity, std::memory_order_release);
}

bool GrungeBoxAudioProcessor::loadSampleForPad(int padIndex, const juce::File& file)
{
    if (padIndex < 0 || padIndex >= GrungeParams::NumPads || !file.existsAsFile())
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (reader == nullptr)
        return false;

    // Ограничиваем one-shot до 8 секунд, чтобы не раздувать RAM
    const int maxSamples = static_cast<int>(std::min<juce::int64>(reader->lengthInSamples,
                                                                  static_cast<juce::int64>(reader->sampleRate * 8.0)));
    auto data = std::make_unique<SampleData>();
    data->sampleRate = reader->sampleRate;
    data->name = file.getFileNameWithoutExtension();
    data->buffer.setSize(static_cast<int>(std::min<unsigned int>(reader->numChannels, 2u)), maxSamples);
    reader->read(&data->buffer, 0, maxSamples, 0, true, true);

    const SampleData* rawPtr = data.get();
    sampleStorage[static_cast<size_t>(padIndex)].push_back(std::move(data));
    loadedSampleNames[static_cast<size_t>(padIndex)] = rawPtr->name;

    // Атомарная подмена указателя — аудиопоток не блокируется
    voices[static_cast<size_t>(padIndex)].setSample(rawPtr);

    // Автоматически выставляем Blend на 50%, если был на нуле
    if (auto* blendParam = apvts.getParameter(GrungeParams::padParamId(padIndex, "blend")))
    {
        if (blendParam->getValue() < 0.05f)
            blendParam->setValueNotifyingHost(0.5f);
    }
    return true;
}

void GrungeBoxAudioProcessor::clearSampleForPad(int padIndex)
{
    if (padIndex < 0 || padIndex >= GrungeParams::NumPads)
        return;
    voices[static_cast<size_t>(padIndex)].setSample(nullptr);
    loadedSampleNames[static_cast<size_t>(padIndex)] = {};
}

juce::String GrungeBoxAudioProcessor::getSampleName(int padIndex) const
{
    if (padIndex >= 0 && padIndex < GrungeParams::NumPads)
        return loadedSampleNames[static_cast<size_t>(padIndex)];
    return {};
}

void GrungeBoxAudioProcessor::randomizePad(int padIndex)
{
    if (padIndex < 0 || padIndex >= GrungeParams::NumPads)
        return;

    juce::Random rng;
    auto setRand = [&](const char* suffix, float minV, float maxV)
    {
        if (auto* p = apvts.getParameter(GrungeParams::padParamId(padIndex, suffix)))
            p->setValueNotifyingHost(p->convertTo0to1(juce::jmap(rng.nextFloat(), minV, maxV)));
    };

    setRand("tune",  -9.0f, 9.0f);
    setRand("decay",  0.05f, 0.75f);
    setRand("punch",  0.25f, 1.0f);
    setRand("tone",   0.25f, 0.80f);
    setRand("drive",  0.10f, 0.75f);
}

float GrungeBoxAudioProcessor::getPadHitLevel(int padIndex) const noexcept
{
    if (padIndex >= 0 && padIndex < GrungeParams::NumPads)
        return voices[static_cast<size_t>(padIndex)].getHitLevel();
    return 0.0f;
}

void GrungeBoxAudioProcessor::copyScopeData(std::array<float, ScopeSize>& dest) const noexcept
{
    const int start = scopeWritePos.load(std::memory_order_relaxed);
    for (int i = 0; i < ScopeSize; ++i)
        dest[static_cast<size_t>(i)] = scopeBuffer[static_cast<size_t>((start + i) % ScopeSize)]
                                           .load(std::memory_order_relaxed);
}

void GrungeBoxAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void GrungeBoxAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* GrungeBoxAudioProcessor::createEditor()
{
    return new GrungeBoxAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GrungeBoxAudioProcessor();
}
