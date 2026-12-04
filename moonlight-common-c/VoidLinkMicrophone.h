#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct VoidLinkMicrophone VoidLinkMicrophone;

// Open after LiStartConnection succeeds. Close after the capture callback stops
// and before LiStopConnection. A NULL result means forwarding is unavailable.
VoidLinkMicrophone* openVoidLinkMicrophone(void);
void closeVoidLinkMicrophone(VoidLinkMicrophone* microphone);
bool sendVoidLinkMicrophoneFrame(VoidLinkMicrophone* microphone, unsigned char* opus, int length);

#ifdef __cplusplus
}
#endif
