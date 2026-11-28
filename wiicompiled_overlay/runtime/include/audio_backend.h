#pragma once

// Tuna Kart: salida de audio con SDL2 (KNULLI no trae SDL3). Misma interfaz
// que la de WiiCompiled.

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

class AudioBackend {
public:
    static AudioBackend& Instance();

    bool Init(uint32_t sampleRate, uint32_t channels);
    void Shutdown();

    // Wii AI DMA frames are big-endian and ordered right, left. SDL expects
    // native-endian interleaved left, right samples.
    bool PushWiiAiSamplesBE16(const uint8_t* data, size_t bytes);
    bool PushSamplesLE16(const int16_t* samples, size_t sampleCount);

    // Applied to the final host output, covering both AX and direct AI DMA.
    void SetMasterVolume(float volume);
    void SetMuted(bool muted);
    // Mutes output without touching the user's persisted mute setting.
    void SetSilenced(bool silenced);

private:
    AudioBackend() = default;
    ~AudioBackend() = default;
    AudioBackend(const AudioBackend&) = delete;
    AudioBackend& operator=(const AudioBackend&) = delete;

    bool EnsureInitializedLocked(uint32_t sampleRate, uint32_t channels);
    bool QueueHasCapacityLocked(uint32_t incomingBytes);
    uint32_t QueueLimitBytesLocked() const;
    float EffectiveGainLocked() const;
    bool QueueLocked(const int16_t* samples, size_t sampleCount);

    mutable std::mutex m_mutex;
    uint32_t m_device = 0;  // SDL_AudioDeviceID
    uint32_t m_sampleRate = 0;
    uint32_t m_channels = 0;
    bool m_initialized = false;
    float m_masterVolume = 1.0f;
    bool m_muted = false;
    bool m_silenced = false;
    bool m_reportedDroppedBlock = false;
    std::vector<int16_t> m_convertBuffer;
    std::vector<int16_t> m_gainBuffer;
};
