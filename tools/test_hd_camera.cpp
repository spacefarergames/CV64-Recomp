#include "common/rt64_hd_effects.h"
#include <thread>
#include <future>
#include <cstdio>
int main() {
    RT64::HD::Camera original;original.playing=true;original.view.fill(7.0f);
    RT64::HD::publishCamera(1234,original);
    std::promise<void> held;
    std::thread writer([&] {std::lock_guard lock(RT64::HD::cameraMutex);held.set_value();std::this_thread::sleep_for(std::chrono::milliseconds(25));});
    held.get_future().wait();RT64::HD::Camera read;
    bool found=RT64::HD::readCamera(1234,read);writer.join();
    if(!found || read.view[0]!=7.0f) {std::puts("FAIL: published camera disappeared under contention");return 1;}
    std::atomic<bool> done=false;
    std::thread stress([&] {for(int i=1;i<=10000;++i) {auto next=original;next.view.fill(float(i));RT64::HD::publishCamera(1234,next);}done=true;});
    unsigned reads=0;
    while(!done) {if(!RT64::HD::readCamera(1234,read)){stress.join();return 2;}for(float v:read.view)if(v!=read.view[0]){stress.join();return 3;}++reads;}
    stress.join();std::printf("Camera publication PASS: contended read retained; %u coherent concurrent reads\n",reads);
}
