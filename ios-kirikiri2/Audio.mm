// SPDX-License-Identifier: GPL-2.0-or-later
#import <AVFoundation/AVFoundation.h>
#include "LegacyDX.h"
#include <cmath>
#include <new>

// Main-thread-owned graph. AVAudioEngine renders on its own audio thread.
// The embedding app owns the AVAudioSession and interruption policy.
struct K2Audio { AVAudioEngine *engine; unsigned voices; };
struct K2Voice {
    K2Audio *owner;
    AVAudioPlayerNode *player;
    AVAudioPCMBuffer *buffer;
    bool scheduled;
};
K2Audio *k2_audio_create(){
    if(!NSThread.isMainThread)return nullptr;
    AVAudioEngine *engine=[AVAudioEngine new];
    if(!engine)return nullptr;
    return new(std::nothrow) K2Audio{engine,0};
}
int k2_audio_destroy(K2Audio *audio){
    if(!NSThread.isMainThread||!audio||audio->voices)return 0;
    [audio->engine stop];
    delete audio;
    return 1;
}
K2Voice *k2_voice_create(K2Audio *audio,const int16_t *pcm,uint32_t frames,
                        uint32_t channels,uint32_t hz){
    if(!NSThread.isMainThread||!audio||!pcm||!frames||frames>8388608||
       (channels!=1&&channels!=2)||hz<8000||hz>192000||audio->voices>=64)return nullptr;
    AVAudioFormat *format=[[AVAudioFormat alloc] initStandardFormatWithSampleRate:hz channels:channels];
    if(!format)return nullptr;
    AVAudioPCMBuffer *buf=[[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:frames];
    AVAudioPlayerNode *player=[AVAudioPlayerNode new];
    if(!player||!buf.floatChannelData)return nullptr;
    buf.frameLength=frames;
    for(unsigned c=0;c<channels;c++){
        float *out=buf.floatChannelData[c];
        for(uint32_t i=0;i<frames;i++)out[i]=pcm[i*channels+c]/32768.f;
    }
    auto *voice=new(std::nothrow) K2Voice{audio,player,buf,false};
    if(!voice)return nullptr;
    [audio->engine attachNode:player];
    [audio->engine connect:player to:audio->engine.mainMixerNode format:format];
    audio->voices++;
    return voice;
}
int k2_voice_gain(K2Voice *v,float volume,float pan){
    if(!NSThread.isMainThread||!v||!std::isfinite(volume)||!std::isfinite(pan)||
       volume<0||volume>1||pan< -1||pan>1)return 0;
    v->player.volume=volume;
    v->player.pan=pan;
    return 1;
}
int k2_voice_start(K2Voice *v,int loop){
    if(!NSThread.isMainThread||!v)return 0;
    AVAudioEngine *e=v->owner->engine;
    if(!e.running&&![e startAndReturnError:nullptr])return 0;
    [v->player stop];
    [v->player scheduleBuffer:v->buffer atTime:nil options:loop?AVAudioPlayerNodeBufferLoops:AVAudioPlayerNodeBufferOptions(0) completionHandler:nil];
    v->scheduled=true;
    [v->player play];
    return 1;
}
int k2_voice_pause(K2Voice *v,int pause){
    if(!NSThread.isMainThread||!v||!v->scheduled)return 0;
    if(pause){[v->player pause];return 1;}
    AVAudioEngine *e=v->owner->engine;
    if(!e.running&&![e startAndReturnError:nullptr])return 0;
    [v->player play];return 1;
}
void k2_voice_stop(K2Voice *v){
    if(!NSThread.isMainThread||!v)return;
    [v->player stop];v->scheduled=false;
}
void k2_voice_destroy(K2Voice *v){
    if(!NSThread.isMainThread||!v)return;
    k2_voice_stop(v);
    [v->owner->engine detachNode:v->player];
    v->owner->voices--;
    delete v;
}
