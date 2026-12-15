#include "VoidLinkMicrophone.h"
#include "Limelight-internal.h"

// The Sunshine/VoidLink wire format: 12-byte little-endian header followed
// by one AES-CBC/PKCS#7-encrypted Opus frame. RTSP negotiates the UDP port.
#define MIC_HEADER_SIZE 12
#define MIC_MAX_OPUS_SIZE 1275
#define MIC_PACKET_TYPE 0x61
#define MIC_PACKET_MAGIC 0x12345678u

struct VoidLinkMicrophone {
    SOCKET socket;
    PPLT_CRYPTO_CONTEXT cipher;
    struct sockaddr_storage address;
    uint32_t keyId;
    uint16_t sequence;
};

VoidLinkMicrophone* openVoidLinkMicrophone(void) {
    uint16_t port = getNegotiatedMicrophonePort();
    if (port == 0) {
        return NULL;
    }

    VoidLinkMicrophone* microphone = calloc(1, sizeof(*microphone));
    if (microphone == NULL) {
        return NULL;
    }

    microphone->socket = bindUdpSocket(RemoteAddr.ss_family, &LocalAddr, AddrLen, 0, SOCK_QOS_TYPE_AUDIO);
    if (microphone->socket == INVALID_SOCKET || setSocketNonBlocking(microphone->socket, true) != 0) {
        closeVoidLinkMicrophone(microphone);
        return NULL;
    }

    microphone->cipher = PltCreateCryptoContext(0);
    if (microphone->cipher == NULL) {
        closeVoidLinkMicrophone(microphone);
        return NULL;
    }

    microphone->address = RemoteAddr;
    if (microphone->address.ss_family == AF_INET) {
        ((struct sockaddr_in*)&microphone->address)->sin_port = htons(port);
    }
    else {
        ((struct sockaddr_in6*)&microphone->address)->sin6_port = htons(port);
    }
    memcpy(&microphone->keyId, StreamConfig.remoteInputAesIv, sizeof(microphone->keyId));
    microphone->keyId = BE32(microphone->keyId);
    return microphone;
}

void closeVoidLinkMicrophone(VoidLinkMicrophone* microphone) {
    if (microphone == NULL) {
        return;
    }
    if (microphone->socket != INVALID_SOCKET) {
        closeSocket(microphone->socket);
    }
    if (microphone->cipher != NULL) {
        PltDestroyCryptoContext(microphone->cipher);
    }
    free(microphone);
}

bool sendVoidLinkMicrophoneFrame(VoidLinkMicrophone* microphone, unsigned char* opus, int length) {
    if (length <= 0 || length > MIC_MAX_OPUS_SIZE) {
        return false;
    }

    unsigned char packet[MIC_HEADER_SIZE + MIC_MAX_OPUS_SIZE + 16] = {0, MIC_PACKET_TYPE};
    uint16_t sequence = microphone->sequence++;
    uint16_t wireSequence = LE16(sequence);
    uint32_t timestamp = LE32((uint32_t)PltGetMillis());
    uint32_t magic = LE32(MIC_PACKET_MAGIC);
    memcpy(packet + 2, &wireSequence, sizeof(wireSequence));
    memcpy(packet + 4, &timestamp, sizeof(timestamp));
    memcpy(packet + 8, &magic, sizeof(magic));

    unsigned char iv[16] = {0};
    uint32_t ivPrefix = BE32(microphone->keyId + sequence);
    memcpy(iv, &ivPrefix, sizeof(ivPrefix));
    int encryptedLength = 0;
    if (!PltEncryptMessage(microphone->cipher, ALGORITHM_AES_CBC,
                           CIPHER_FLAG_RESET_IV | CIPHER_FLAG_FINISH,
                           (unsigned char*)StreamConfig.remoteInputAesKey, sizeof(StreamConfig.remoteInputAesKey),
                           iv, sizeof(iv), NULL, 0, opus, length, packet + MIC_HEADER_SIZE, &encryptedLength)) {
        return false;
    }

    int packetLength = MIC_HEADER_SIZE + encryptedLength;
    return sendto(microphone->socket, (const char*)packet, packetLength, 0,
                  (const struct sockaddr*)&microphone->address, AddrLen) == packetLength;
}
