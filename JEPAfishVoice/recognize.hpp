#pragma once
#include <Arduino.h>
#include "voice_input.hpp"
#include "pocket_voice.hpp"
#include "mn5_phonemes.hpp"
#include "esp_mn_models.h"
#include "esp_mn_speech_commands.h"
#include "model_path.h"
#include "esp_partition.h"
#include "mbedtls/sha256.h"

// No wake word, no network. MultiNet sees one mono microphone only while
// the listening prompt is visible. A result is a proposal, never an action.
namespace listener {
using pocket_voice::Grammar;
inline srmodel_list_t* models=nullptr;
inline char* name=nullptr;
inline bool validModel() {
    const auto *p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"model");
    constexpr size_t required=2468362;
    if(!p || p->address!=0x500000 || p->size<required)return false;
    static constexpr uint8_t pinned[32]={0x03,0x12,0xf2,0xdd,0xe9,0x58,0x1c,0xd6,0x04,0xe7,0x52,0xfb,0xfa,0x28,0x7d,0x68,0x7a,0x2a,0xcc,0x06,0x31,0xe5,0x93,0xa3,0x5a,0x24,0xc4,0xa5,0x18,0xd7,0x58,0x79};
    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    uint8_t buf[2048], digest[32];
    bool ok=mbedtls_sha256_starts(&sha,0)==0;
    for(size_t n=0;n<required && ok;n+=sizeof buf) {
        const size_t len=std::min(sizeof buf,required-n);
        ok=esp_partition_read(p,n,buf,len)==ESP_OK && mbedtls_sha256_update(&sha,buf,len)==0;
    }
    ok=ok && !mbedtls_sha256_finish(&sha,digest) && !memcmp(pinned,digest,32);
    mbedtls_sha256_free(&sha);
    return ok;
}
inline bool initialize() {
    if(!validModel()){Serial.println("Missing or mismatched speech model. Manual controls only.");return false;}
    models=esp_srmodel_init("model");
    if (!models) return false;
    name=esp_srmodel_filter(models,ESP_MN_PREFIX,ESP_MN_ENGLISH);
    return name && !std::strncmp(name,"mn5q8_en",8);
}
struct Session {
    const esp_mn_iface_t* net=nullptr;
    model_iface_data_t* data=nullptr;
    bool dictionary=false, capturing=false;
    int accepted=0, chunk=0;
    ~Session() {
        if(capturing) voice_input::stop();
        if(dictionary) esp_mn_commands_free();
        if(net && data) net->destroy(data);
    }
    void add(unsigned id,const char* text) {
        char buffer[64]{};
        if(accepted<198 && pocket_voice::phonemes(text,buffer,sizeof buffer)
            && esp_mn_commands_add(id,buffer)==ESP_OK) ++accepted;
    }
    bool prepare(const Grammar& grammar) {
        if(!name || !(net=esp_mn_handle_from_name(name)))return false;
        data=net->create(name,5500);
        if(!data) return false;
        chunk=net->get_samp_chunksize(data);
        if(chunk<=0 || chunk>1024 || net->get_samp_rate(data)!=16000) return false;
        dictionary=esp_mn_commands_alloc(net,data)==ESP_OK;
        if(!dictionary) return false;
        unsigned castles=0, only=0;
        char phrase[80]{};
        for(unsigned i=1;i<=grammar.count();++i){
            if(!grammar.command(i,phrase,sizeof phrase))continue;
            add(i,phrase);
            if(!std::strncmp(phrase,"castle ",7)){
                ++castles;only=i;
                add(i, std::strstr(phrase,"queen") ? "castle long":"castle short");
            }
        }
        if(castles) add(castles==1?only:250,"castle");
        // Distinct file names help with the similar sounds of B, D, E and G.
        for(unsigned i=1;i<=grammar.count() && accepted<185;++i){
            if(grammar.command(i,phrase,sizeof phrase,pocket_voice::Style::Radio)
                && std::strncmp(phrase,"castle ",7) && std::strcmp(phrase,"undo"))add(i,phrase);
        }
        if(!accepted)return false;
        auto* errors=esp_mn_commands_update();
        if(errors && errors->num) Serial.printf("Unsupported phrases: %d\n",errors->num);
        if(errors && errors->num>=accepted)return false;
        net->clean(data);
        return true;
    }
    int recognize(void (*onReady)()) {
        int16_t samples[1024]{};
        capturing=voice_input::start();
        if(!capturing)return -2;
        for(int i=0;i<16000;i+=chunk){
            if(!voice_input::read(samples,chunk))return -2;
            M5.update();
            if(M5.BtnA.wasPressed())return -3;
        }
        onReady();
        const uint32_t start=millis();
        while(millis()-start<6200){
            M5.update();
            if(M5.BtnA.wasPressed()) return -3;
            if(!voice_input::read(samples,chunk))return -2;
            const auto state=net->detect(data,samples);
            if(state==ESP_MN_STATE_TIMEOUT) return 0;
            if(state==ESP_MN_STATE_DETECTED){
                auto* r=net->get_results(data);
                if(!r || r->num<1 || !(r->prob[0]>=.45f)) return 0;
                for(int i=1;i<r->num;i++)
                    if(r->command_id[i]!=r->command_id[0] && r->prob[0]-r->prob[i]<.075f)return -4;
                Serial.printf("Voice candidate %d  score %.3f\n",r->command_id[0],r->prob[0]);
                return r->command_id[0];
            }
            delay(1);
        }
        return 0;
    }
};
} // namespace listener
