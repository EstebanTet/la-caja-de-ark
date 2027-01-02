#pragma once
// Only what the app uses, with libwebp: android.cpp.
#include <cstddef>
#include <cstdint>
struct AImageDecoder;
typedef struct AImageDecoder AImageDecoderHeaderInfo;
enum { ANDROID_IMAGE_DECODER_SUCCESS = 0 };
int AImageDecoder_createFromBuffer(const void* file, size_t size, AImageDecoder** out);
const AImageDecoderHeaderInfo* AImageDecoder_getHeaderInfo(const AImageDecoder*);
int32_t AImageDecoderHeaderInfo_getWidth(const AImageDecoderHeaderInfo*);
int32_t AImageDecoderHeaderInfo_getHeight(const AImageDecoderHeaderInfo*);
int AImageDecoder_setUnpremultipliedRequired(AImageDecoder*, bool);
int AImageDecoder_setAndroidBitmapFormat(AImageDecoder*, int32_t);
int AImageDecoder_decodeImage(AImageDecoder*, void* to, size_t stride, size_t size);
void AImageDecoder_delete(AImageDecoder*);
