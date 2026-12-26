#include "audio/AudioDevice.h"

#include <AudioToolbox/AudioToolbox.h>

#include "audio/Synth.h"

namespace fy {

struct AudioDevice::Impl {
  Callback callback;
  AudioUnit unit = nullptr;
  bool running = false;

  static OSStatus render(void* self, AudioUnitRenderActionFlags*, const AudioTimeStamp*, UInt32, UInt32 frames, AudioBufferList* data) {
    static_cast<Impl*>(self)->callback(static_cast<float*>(data->mBuffers[0].mData), static_cast<int>(frames));
    return noErr;
  }

  bool open() {
    AudioComponentDescription description{};
    description.componentType = kAudioUnitType_Output;
    description.componentSubType = kAudioUnitSubType_DefaultOutput;
    description.componentManufacturer = kAudioUnitManufacturer_Apple;
    AudioComponent component = AudioComponentFindNext(nullptr, &description);
    if (!component || AudioComponentInstanceNew(component, &unit) != noErr) return false;

    AudioStreamBasicDescription format{};
    format.mSampleRate = kSampleRate;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked;
    format.mChannelsPerFrame = 2;
    format.mBitsPerChannel = 32;
    format.mFramesPerPacket = 1;
    format.mBytesPerFrame = format.mBytesPerPacket = 2 * sizeof(float);
    const AURenderCallbackStruct input{&Impl::render, this};
    return AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &format, sizeof format) == noErr &&
           AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &input, sizeof input) == noErr && AudioUnitInitialize(unit) == noErr && AudioOutputUnitStart(unit) == noErr;
  }
};

AudioDevice::AudioDevice(Callback callback) : impl_(std::make_unique<Impl>()) {
  impl_->callback = std::move(callback);
  impl_->running = impl_->open();
}

AudioDevice::~AudioDevice() {
  if (!impl_->unit) return;
  AudioOutputUnitStop(impl_->unit);
  AudioUnitUninitialize(impl_->unit);
  AudioComponentInstanceDispose(impl_->unit);
}

bool AudioDevice::running() const { return impl_->running; }

}  // namespace fy
