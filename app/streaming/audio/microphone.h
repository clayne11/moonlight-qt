#pragma once

#include "SDL_compat.h"
#include <opus.h>
#include <array>

#ifdef __APPLE__
#include <functional>
void requestMicrophonePermission(std::function<void(bool)> completion);
#endif

struct VoidLinkMicrophone;

class MicrophoneCapture
{
public:
    MicrophoneCapture() = default;
    ~MicrophoneCapture();
    MicrophoneCapture(const MicrophoneCapture&) = delete;
    MicrophoneCapture& operator=(const MicrophoneCapture&) = delete;

    bool start();
    void stop();
    bool isActive() const { return m_Device != 0; }
    bool ownsDevice(SDL_AudioDeviceID device) const { return isActive() && m_Device == device; }

private:
    static constexpr int SampleRate = 48000;
    static constexpr int FrameSamples = SampleRate / 50;
    static void SDLCALL capture(void* context, Uint8* data, int length);

    VoidLinkMicrophone* m_Transport = nullptr;
    OpusEncoder* m_Encoder = nullptr;
    SDL_AudioDeviceID m_Device = 0;
    bool m_AudioInitialized = false;
    std::array<opus_int16, FrameSamples> m_Frame;
    size_t m_BytesInFrame = 0;
};
