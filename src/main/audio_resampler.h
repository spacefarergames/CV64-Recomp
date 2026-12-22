#pragma once
#include "SDL.h"
#include <cstdint>
#include <algorithm>
#include <stdexcept>
#include <vector>

namespace cv64hd {
// SDL_AudioStream retains filter history across packets. Rebuilding a standalone
// CVT for every packet needs manual overlap and can create audible boundaries.
class AudioResampler {
    SDL_AudioStream* stream_=nullptr;
    uint32_t input_=0,output_=0,channels_=0;
    std::vector<float> pending_;size_t pendingSamples_=0;
    void drain(std::vector<float>& output) {
        const int available=SDL_AudioStreamAvailable(stream_);
        if(available<0) throw std::runtime_error(SDL_GetError());
        output.resize(size_t(available)/sizeof(float));
        if(available && SDL_AudioStreamGet(stream_,output.data(),available)!=available) throw std::runtime_error(SDL_GetError());
    }
public:
    ~AudioResampler() {if(stream_)SDL_FreeAudioStream(stream_);}
    bool reset(uint32_t input,uint32_t output,uint32_t channels) {
        if(stream_ && input==input_ && output==output_ && channels==channels_)return false;
        if(stream_)SDL_FreeAudioStream(stream_);
        stream_=SDL_NewAudioStream(AUDIO_F32SYS,Uint8(channels),int(input),AUDIO_F32SYS,Uint8(channels),int(output));
        if(!stream_)throw std::runtime_error(SDL_GetError());
        input_=input;output_=output;channels_=channels;pending_.resize(channels*256);pendingSamples_=0;return true;
    }
    void put(const float* input,size_t samples,std::vector<float>& output) {
        // Normalize source packet sizes. SDL2's resampler otherwise rounds its
        // padding differently for large and small puts, causing boundary drift.
        while(samples) {
            size_t count=std::min(samples,pending_.size()-pendingSamples_);
            std::copy_n(input,count,pending_.data()+pendingSamples_);
            input+=count;samples-=count;pendingSamples_+=count;
            if(pendingSamples_==pending_.size()) {
                if(SDL_AudioStreamPut(stream_,pending_.data(),int(pendingSamples_*sizeof(float)))<0)throw std::runtime_error(SDL_GetError());
                pendingSamples_=0;
            }
        }
        drain(output);
    }
    void finish(std::vector<float>& output) {
        if(pendingSamples_) {
            if(SDL_AudioStreamPut(stream_,pending_.data(),int(pendingSamples_*sizeof(float)))<0)throw std::runtime_error(SDL_GetError());
            pendingSamples_=0;
        }
        if(SDL_AudioStreamFlush(stream_)<0)throw std::runtime_error(SDL_GetError());drain(output);
    }
};
}
