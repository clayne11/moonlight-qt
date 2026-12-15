#include "microphone.h"

#import <AVFoundation/AVFoundation.h>
#import <dispatch/dispatch.h>

void requestMicrophonePermission(std::function<void(bool)> completion)
{
    const AVAuthorizationStatus status = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
    if (status != AVAuthorizationStatusNotDetermined) {
        completion(status == AVAuthorizationStatusAuthorized);
        return;
    }

    [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL granted) {
        dispatch_async(dispatch_get_main_queue(), ^{
            completion(granted);
        });
    }];
}
