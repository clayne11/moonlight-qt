#include "microphone.h"
#include "VoidLinkMicrophone.h"

#include <algorithm>
#include <cstring>

MicrophoneCapture::~MicrophoneCapture()
{
    stop();
}

bool MicrophoneCapture::start()
{
    m_Transport = openVoidLinkMicrophone();
    if (m_Transport == nullptr) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Encrypted microphone forwarding is unavailable on this host");
        return false;
    }

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not initialize microphone audio: %s", SDL_GetError());
        stop();
        return false;
    }
    m_AudioInitialized = true;

    int error;
    m_Encoder = opus_encoder_create(SampleRate, 1, OPUS_APPLICATION_VOIP, &error);
    if (m_Encoder == nullptr || opus_encoder_ctl(m_Encoder, OPUS_SET_BITRATE(32000)) != OPUS_OK) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not initialize microphone Opus encoder");
        stop();
        return false;
    }

    SDL_AudioSpec spec = {};
    spec.freq = SampleRate;
    spec.format = AUDIO_S16SYS;
    spec.channels = 1;
    spec.samples = 512;
    spec.callback = &MicrophoneCapture::capture;
    spec.userdata = this;
    m_Device = SDL_OpenAudioDevice(nullptr, SDL_TRUE, &spec, nullptr, 0);
    if (m_Device == 0) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Could not open the default microphone: %s", SDL_GetError());
        stop();
        return false;
    }

    SDL_PauseAudioDevice(m_Device, 0);
    return true;
}

void MicrophoneCapture::stop()
{
    if (m_Device != 0) {
        SDL_CloseAudioDevice(m_Device);
        m_Device = 0;
    }
    if (m_Encoder != nullptr) {
        opus_encoder_destroy(m_Encoder);
        m_Encoder = nullptr;
    }
    closeVoidLinkMicrophone(m_Transport);
    m_Transport = nullptr;
    m_BytesInFrame = 0;
    if (m_AudioInitialized) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        m_AudioInitialized = false;
    }
}

void SDLCALL MicrophoneCapture::capture(void* context, Uint8* data, int length)
{
    auto& microphone = *static_cast<MicrophoneCapture*>(context);
    auto* frameBytes = reinterpret_cast<Uint8*>(microphone.m_Frame.data());
    constexpr size_t FrameBytes = FrameSamples * sizeof(opus_int16);
    for (size_t remaining = length; remaining > 0;) {
        const size_t copied = std::min(remaining, FrameBytes - microphone.m_BytesInFrame);
        std::memcpy(frameBytes + microphone.m_BytesInFrame, data, copied);
        data += copied;
        remaining -= copied;
        microphone.m_BytesInFrame += copied;

        if (microphone.m_BytesInFrame == FrameBytes) {
            unsigned char packet[1275];
            const int encoded = opus_encode(microphone.m_Encoder, microphone.m_Frame.data(),
                                            FrameSamples, packet, sizeof(packet));
            if (encoded > 0) {
                sendVoidLinkMicrophoneFrame(microphone.m_Transport, packet, encoded);
            }
            microphone.m_BytesInFrame = 0;
        }
    }
}
