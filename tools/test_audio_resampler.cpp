#define SDL_MAIN_HANDLED
#include "../src/main/audio_resampler.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <stdexcept>
static std::vector<float> run(const std::vector<float>& input,size_t packet,uint32_t rate) {
    cv64hd::AudioResampler converter;converter.reset(rate,48000,2);
    std::vector<float> result,block;
    for(size_t begin=0;begin<input.size();begin+=packet) {
        converter.put(input.data()+begin,std::min(packet,input.size()-begin),block);
        result.insert(result.end(),block.begin(),block.end());
    }
    converter.finish(block);result.insert(result.end(),block.begin(),block.end());return result;
}
int main() { try {
    if(SDL_Init(0)<0)return 2;
    for(uint32_t rate:{22050u,32000u,44100u,48000u}) {
        std::vector<float> input(rate*2);
        for(size_t f=0;f<input.size()/2;++f) {input[f*2]=0.3f*std::sin(float(f)*6.2831853f*440.0f/rate);input[f*2+1]=0.2f*std::sin(float(f)*6.2831853f*713.0f/rate);}
        auto reference=run(input,input.size(),rate);
        auto blocked=run(input,512,rate);
        printf("rate %u reference=%zu blocked=%zu\n",rate,reference.size(),blocked.size());fflush(stdout);
        if(reference.size()!=blocked.size())throw std::runtime_error("packet size changes audio duration");
        float error=0;
        for(size_t i=0;i<blocked.size();++i) {if(!std::isfinite(blocked[i]))throw std::runtime_error("nonfinite output");error=std::max(error,std::abs(reference[i]-blocked[i]));}
        printf("error %.9f\n",error);fflush(stdout);
        if(error>1e-5f)throw std::runtime_error("resampling changes at packet boundaries");
        printf("Audio %u -> 48000: %zu stereo frames, packet continuity error %.8f\n",rate,blocked.size()/2,error);
    }
    SDL_Quit();
    return 0;
} catch(const std::exception& e) {fprintf(stderr,"Audio test: %s\n",e.what());return 1;}
}
