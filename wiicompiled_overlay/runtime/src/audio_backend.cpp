// Tuna Kart: AudioBackend sobre SDL2 (cola de audio). La lógica de cola es
// la de WiiCompiled: 120 ms como máximo; si la cola está llena se descarta el
// bloque nuevo y se conserva el audio continuo que ya estaba.
#include "audio_backend.h"

#include "runtime_log.h"

#include <SDL.h>

#include <algorithm>
#include <cstdint>
#include <iostream>

AudioBackend& AudioBackend::Instance() {
    static AudioBackend instance;
    return instance;
}

float AudioBackend::EffectiveGainLocked() const {
    return m_muted || m_silenced ? 0.0f : m_masterVolume;
}

void AudioBackend::SetMasterVolume(float volume) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_masterVolume = std::clamp(volume, 0.0f, 1.0f);
}

void AudioBackend::SetMuted(bool muted) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_muted = muted;
}

void AudioBackend::SetSilenced(bool silenced) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_silenced = silenced;
}

bool AudioBackend::EnsureInitializedLocked(uint32_t sampleRate, uint32_t channels) {
    if (m_initialized && m_sampleRate == sampleRate && m_channels == channels) {
        return true;
    }
    if (m_device) {
        SDL_CloseAudioDevice(m_device);
        m_device = 0;
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        RT_LOG(RT_TAG_AUDIO) << "SDL_InitSubSystem(SDL_INIT_AUDIO) failed: " << SDL_GetError() << std::endl;
        return false;
    }
    SDL_AudioSpec want{};
    want.freq = static_cast<int>(sampleRate);
    want.format = AUDIO_S16LSB;
    want.channels = static_cast<Uint8>(channels);
    // 512 cuadros (~16 ms a 32 kHz): poca latencia sin cortes en la H700.
    want.samples = 512;
    want.callback = nullptr;  // SDL_QueueAudio
    SDL_AudioSpec have{};
    const SDL_AudioDeviceID dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, SDL_AUDIO_ALLOW_SAMPLES_CHANGE);
    if (dev == 0) {
        RT_LOG(RT_TAG_AUDIO) << "SDL_OpenAudioDevice failed: " << SDL_GetError() << std::endl;
        return false;
    }
    SDL_PauseAudioDevice(dev, 0);
    m_device = dev;
    m_sampleRate = sampleRate;
    m_channels = channels;
    m_initialized = true;
    RT_LOG(RT_TAG_AUDIO) << "audio SDL2: " << have.freq << " Hz, " << static_cast<int>(have.channels)
                         << " canales, " << have.samples << " cuadros por búfer ("
                         << SDL_GetCurrentAudioDriver() << ")" << std::endl;
    return true;
}

bool AudioBackend::Init(uint32_t sampleRate, uint32_t channels) {
    std::lock_guard<std::mutex> lock(m_mutex);
    return EnsureInitializedLocked(sampleRate, channels);
}

void AudioBackend::Shutdown() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_device) {
        SDL_CloseAudioDevice(m_device);
        m_device = 0;
    }
    if (m_initialized) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    m_initialized = false;
    m_sampleRate = 0;
    m_channels = 0;
    m_reportedDroppedBlock = false;
    m_convertBuffer.clear();
}

uint32_t AudioBackend::QueueLimitBytesLocked() const {
    constexpr uint32_t queueMs = 120;
    const uint64_t bytesPerSecond = static_cast<uint64_t>(m_sampleRate) * m_channels * sizeof(int16_t);
    return static_cast<uint32_t>((bytesPerSecond * queueMs) / 1000u);
}

bool AudioBackend::QueueHasCapacityLocked(uint32_t incomingBytes) {
    if (!m_device) {
        return false;
    }
    const uint32_t queued = SDL_GetQueuedAudioSize(m_device);
    const uint32_t maxQueued = QueueLimitBytesLocked();
    if (static_cast<uint64_t>(queued) + incomingBytes > maxQueued) {
        if (!m_reportedDroppedBlock) {
            m_reportedDroppedBlock = true;
            RT_LOG(RT_TAG_AUDIO) << "output queue full (" << queued << "/" << maxQueued
                                 << " bytes); dropping blocks to preserve continuity" << std::endl;
        }
        return false;
    }
    return true;
}

bool AudioBackend::QueueLocked(const int16_t* samples, size_t sampleCount) {
    const uint32_t lenBytes = static_cast<uint32_t>(sampleCount * sizeof(int16_t));
    if (!QueueHasCapacityLocked(lenBytes)) {
        return true;
    }
    const float gain = EffectiveGainLocked();
    const int16_t* out = samples;
    if (gain < 0.999f) {
        // SDL2 no tiene ganancia por flujo: se aplica aquí.
        if (m_gainBuffer.size() < sampleCount) {
            m_gainBuffer.resize(sampleCount);
        }
        for (size_t i = 0; i < sampleCount; ++i) {
            m_gainBuffer[i] = static_cast<int16_t>(static_cast<float>(samples[i]) * gain);
        }
        out = m_gainBuffer.data();
    }
    if (SDL_QueueAudio(m_device, out, lenBytes) != 0) {
        RT_LOG(RT_TAG_AUDIO) << "SDL_QueueAudio failed: " << SDL_GetError() << std::endl;
        return false;
    }
    return true;
}

bool AudioBackend::PushWiiAiSamplesBE16(const uint8_t* data, size_t bytes) {
    if (!data || bytes == 0) {
        return false;
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_initialized || !m_device) {
        return false;
    }
    const size_t sampleCount = bytes / sizeof(int16_t);
    if (sampleCount == 0) {
        return false;
    }
    if (m_convertBuffer.size() < sampleCount) {
        m_convertBuffer.resize(sampleCount);
    }
    const size_t frameCount = sampleCount / 2;
    for (size_t frame = 0; frame < frameCount; ++frame) {
        const size_t rightOffset = frame * 4;
        const size_t leftOffset = rightOffset + 2;
        const uint16_t right = static_cast<uint16_t>(data[rightOffset]) << 8 |
                               static_cast<uint16_t>(data[rightOffset + 1]);
        const uint16_t left = static_cast<uint16_t>(data[leftOffset]) << 8 |
                              static_cast<uint16_t>(data[leftOffset + 1]);
        m_convertBuffer[frame * 2] = static_cast<int16_t>(left);
        m_convertBuffer[frame * 2 + 1] = static_cast<int16_t>(right);
    }
    return QueueLocked(m_convertBuffer.data(), frameCount * 2);
}

bool AudioBackend::PushSamplesLE16(const int16_t* samples, size_t sampleCount) {
    if (!samples || sampleCount == 0) {
        return false;
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_initialized || !m_device) {
        return false;
    }
    return QueueLocked(samples, sampleCount);
}
