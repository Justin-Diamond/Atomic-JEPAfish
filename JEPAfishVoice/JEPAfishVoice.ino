// JEPAfish by Justin Diamond. AtomS3R V1B + M5 Atomic Voice Base.
// The microphone is opt-in for one turn. Only an explicit click can play.
#include <Arduino.h>
#include <atomic>
#include "screen.hpp"
#include "recognize.hpp"

SET_LOOP_TASK_STACK_SIZE(28 * 1024);
using pocket::Phase;
static pocket::Game game;
static pocket::Screen screen;
static pocket::Tilt tilt;
static pocket_voice::Grammar grammar;
static TaskHandle_t worker;
static jf::Result answer;
static std::atomic<bool> done{false};
static bool ready, audioReady, manual, boardView, swallow, undoAfter, askingUndo, askingReset;
static unsigned turns;
static int signX=-1,signY=-1;
static bool swapAxes;
static float rawX,rawY;
static char lastBlack[12]{};
static uint32_t noInputUntil=0;
static char lineIn[92];
static size_t nIn;
static bool overflowIn;

static void label(int y, const char* s, int size, uint16_t color) {
    while(size>1 && 6*int(strlen(s))*size>126)--size;
    screen.image.setTextSize(size);
    screen.text(std::max(0,64-3*int(strlen(s))*size),y,s,color);
}
static void panel(const char* heading,const char* big,const char* detail,const char* action,const char* secondary,bool reply=false){
    using S=pocket::Screen;
    auto& image=screen.image;
    image.fillScreen(S::black);
    const uint16_t accent=reply?S::mint:S::gold;
    label(6,heading,1,accent);
    image.drawFastHLine(10,21,108,0x39c7);
    const int scale=std::max(1,std::min(5,21/std::max(1,int(strlen(big)))));
    label(46-4*scale,big,scale,S::white);
    label(70,detail,2,accent);
    label(98,action,1,S::white);
    label(113,secondary,1,0xbdf7);
    image.setTextSize(1);
    image.pushSprite(0,0);
}
static void resetTilt(){
    tilt.axis=0;tilt.centered=false;
}
static void drawUI(){
    char detail[24]{}, header[24]{};
    if(askingUndo||askingReset){
        panel("CONFIRM",askingUndo?"Undo?":"New?",askingUndo?"Last turn":"New game","Tap to confirm","Hold to cancel");return;
    }
    if(boardView && game.phase!=Phase::Error){
        screen.draw(game,"Tap to return");return;
    }
    const char* uci=game.phase==Phase::Confirm?game.moves[game.cursor]:game.last;
    if(*uci)snprintf(detail,sizeof detail,"%.2s - %s",uci,uci+2);
    switch(game.phase){
    case Phase::Select:
        if(manual){screen.draw(game);return;}
        if(*lastBlack)snprintf(header,sizeof header,"Last: ...%s",lastBlack);
        else strcpy(header,"JEPAfish");
        panel(header, game.check?"Check":"White",audioReady?"Your move":"Manual",
              audioReady?"Tap to speak":"Tap for pieces","Tilt for board");break;
    case Phase::Confirm:panel("YOUR MOVE?",game.notation,detail,"Tap to confirm","Hold to cancel");break;
    case Phase::Thinking:panel("YOUR MOVE",game.notation,detail,"JEPAfish thinking","Hold for undo");break;
    case Phase::Reply:panel("JEPAfish",game.notation,detail,game.check?"Check! Tap for turn":"Tap for next move","Hold for undo",true);break;
    case Phase::Finished:panel(game.message,game.notation,detail,"Tap for new game","Hold for undo",true);break;
    case Phase::Error:panel("STOPPED","Error",game.message,"Check USB log","Reset to retry");break;
    }
}
static void metrics(const char* context){
    Serial.printf("%s: PSRAM free %lu, largest %lu, hash %lu, workspace %lu, heap free %lu\n",context,
        (unsigned long)ESP.getFreePsram(),(unsigned long)ESP.getMaxAllocPsram(),(unsigned long)jf::hashBytes(),
        (unsigned long)jf::workspaceBytes(),(unsigned long)ESP.getFreeHeap());
}
static bool fullCache(){
    constexpr size_t bytes=4194304;
    if(jf::hashBytes()==bytes)return true;
    if(jf::hashBytes())jf::releaseHash();
    if(jf::restoreHash(4) && jf::hashBytes()==bytes)return true;
    metrics("Cache allocation failed");game.fail("Cache <4M");drawUI();return false;
}
static void searchTask(void*){
    for(;;){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        answer=jf::think(750);
        done.store(true,std::memory_order_release);
    }
}
static void applyUI(){
    resetTilt();boardView=false;
    if(game.phase==Phase::Confirm){
        Serial.printf("Pending %s (%s). Tap to confirm or hold to cancel.\n",game.moves[game.cursor],game.notation);
    }
    if(game.phase==Phase::Thinking){
        if(!fullCache())return;
        Serial.printf("You %s (%s)\n",game.last,game.notation);
        metrics("Search");drawUI();xTaskNotifyGive(worker);return;
    }
    drawUI();
}
static void flashHint(const char* s){
    Serial.println(s);
    panel("JEPAfish","Try again",s,"No move played","Tap to retry");
    delay(1100);
}
static void suppress(){
    // Never interpret a press made while recognition was running as confirmation.
    M5.update();
    swallow=true;noInputUntil=millis()+300;
    while(Serial.available())Serial.read();
    nIn=0;overflowIn=false;
    resetTilt();
}
static bool buildGrammar(){
    return game.white && (game.phase==Phase::Select || game.phase==Phase::Reply)
        && grammar.build(game.position,game.moves,game.count,turns>0);
}
static void proposeResult(pocket_voice::Result r){
    char move[6]{};
    if(r.status==pocket_voice::Status::Ambiguous)flashHint("Which one?");
    else if(r.status!=pocket_voice::Status::Proposed||!grammar.peek(move,sizeof move))flashHint("Not legal");
    else if(!strcmp(move,"undo"))askingUndo=turns>0;
    else if(!game.propose(move))flashHint("Not legal");
    grammar.cancel();
    manual=false;
    applyUI();
}
static void listenReady(){
    panel("MIC ON","Speak","Your move","Say one move","Tap to cancel",true);
    Serial.println("Listening");
}
static void listen(){
    if(!audioReady||!buildGrammar())return;
    panel("VOICE","Wait","Preparing","Speak at the prompt","Offline");
    int id=-1;
    const auto rev=grammar.revision();
    if(jf::releaseHash()){
        metrics("Before listening");
        listener::Session session;
        if(session.prepare(grammar)){
            panel("MIC WARMING UP","Wait","Get ready","Speak at the prompt","Offline");
            metrics("Listening");id=session.recognize(listenReady);
        }
    }
    if(!fullCache()){suppress();return;}
    metrics("Restored");
    if(id>0 && id!=250)proposeResult(grammar.proposeId(id,rev));
    else {
        if(id!=-3)flashHint(id==-2?"Mic error":id==-1?"Voice init":id==-4||id==250?"Which one?":"Not heard");
        applyUI();
    }
    suppress();
}
static void cancelAction(){
    if(askingUndo||askingReset){askingUndo=askingReset=false;}
    else if(boardView){boardView=false;}
    else if(game.phase==Phase::Confirm)game.cancel();
    else if(manual && game.choosingTarget)game.back();
    else manual=false;
    applyUI();
}
static void confirmAction(){
    if(askingUndo||askingReset){
        if(askingReset){game.restart();turns=0;}
        else if(turns && game.undo())--turns;
        askingReset=askingUndo=manual=false;lastBlack[0]=0;
    } else if(game.phase==Phase::Confirm){
        if(!fullCache())return;
        if(game.confirm())++turns;
        manual=false;
    } else return;
    applyUI();
}
static void holdAction(){
    if(askingUndo||askingReset||boardView||game.phase==Phase::Confirm){cancelAction();return;}
    if(game.phase==Phase::Thinking){undoAfter=true;return;}
    if(turns){askingUndo=true;drawUI();}
    else {manual=false;drawUI();}
}
static void tapAction(){
    if(boardView){boardView=false;drawUI();return;}
    if(askingUndo||askingReset||game.phase==Phase::Confirm){confirmAction();return;}
    if(game.phase==Phase::Finished){askingReset=true;drawUI();return;}
    if(game.phase==Phase::Reply){game.press();manual=false;applyUI();return;}
    if(game.phase!=Phase::Select)return;
    if(!manual){
        if(audioReady)listen();
        else{manual=true;drawUI();}
    } else {
        if(game.choosingTarget)game.propose(game.moves[game.cursor]);
        else game.press();
        applyUI();
    }
}
static void command(const char* s){
    if(game.phase==Phase::Thinking){Serial.println("Thinking");return;}
    if(!strcmp(s,"fen")){Serial.println(game.position);return;}
    if(!strcmp(s,"stats")){metrics("Idle");return;}
    if(!strcmp(s,"cancel")||!strcmp(s,"back")){cancelAction();return;}
    if(!strcmp(s,"confirm")){if(!boardView)confirmAction();return;}
    if(askingUndo||askingReset||game.phase==Phase::Confirm){Serial.println("Confirm or cancel first");return;}
    if(!strcmp(s,"new")){boardView=false;askingReset=true;drawUI();return;}
    if(!strcmp(s,"undo")){if(turns){boardView=false;askingUndo=true;drawUI();}return;}
    if(!strcmp(s,"zero")){tilt.zero(rawX,rawY);return;}
    if(!strcmp(s,"flipx")){signX=-signX;return;}
    if(!strcmp(s,"flipy")){signY=-signY;return;}
    if(!strcmp(s,"swap")){swapAxes=!swapAxes;return;}
    if(!strcmp(s,"board")){boardView=!boardView;drawUI();return;}
    if(!buildGrammar())return;
    if(!strcmp(s,"moves")){
        char text[80];for(unsigned i=1;i<=grammar.count();++i)
            if(grammar.command(i,text,sizeof text))Serial.println(text);
        return;
    }
    if(!strcmp(s,"listen")){listen();return;}
    if(game.propose(s)){manual=false;applyUI();}
    else proposeResult(grammar.propose(s));
    suppress();
}
static void readUSB(){
    for(int i=0;i<100 && Serial.available();++i){
        int c=Serial.read();
        if(c=='\n'||c=='\r'){
            lineIn[nIn]=0;
            bool valid=!overflowIn&&nIn>0;
            nIn=0;overflowIn=false;
            if(valid)command(lineIn);
            if(swallow)return;
        } else if(nIn+1<sizeof(lineIn)&&c>=32&&c<=126)lineIn[nIn++]=char(c);
        else overflowIn=true;
    }
}
void setup(){
    const bool micPresent=voice_input::begin();
    Serial.begin(115200);
    M5.BtnA.setHoldThresh(800);
    if(!screen.begin()){Serial.println("LCD failed");return;}
    screen.banner("JEPAfish","Starting");
    audioReady=micPresent && listener::initialize();
    if(ESP.getPsramSize()<7*1024*1024 || !jf::begin() || !fullCache() ||
       xTaskCreatePinnedToCore(searchTask,"chess",48*1024,nullptr,1,&worker,0)!=pdPASS){
        screen.banner("No RAM","Check OPI PSRAM");return;
    }
    metrics("Ready");
    game.restart();ready=true;applyUI();suppress();
}
void loop(){
    delay(12);if(!ready)return;
    M5.update();
    if(game.phase==Phase::Thinking && done.exchange(false,std::memory_order_acquire)){
        if(!game.move(answer.move,true))game.fail("No move");
        else{
            Serial.printf("JEPAfish %s (%s), depth %d, %lu nodes, %lu ms\n",answer.move,game.notation,answer.depth,
                (unsigned long)answer.nodes,(unsigned long)answer.elapsedMs);
            snprintf(lastBlack,sizeof lastBlack,"%s",game.notation);
        }
        if(undoAfter)askingUndo=turns>0;
        undoAfter=false;applyUI();suppress();
    }
    if(swallow){
        if(!M5.BtnA.isPressed() && int32_t(millis()-noInputUntil)>=0)swallow=false;
        return;
    }
    if(M5.BtnA.wasHold())holdAction();
    else if(M5.BtnA.wasClicked() && game.phase!=Phase::Thinking)tapAction();
    readUSB();
    if(!M5.Imu.update()||swallow)return;
    const auto data=M5.Imu.getImuData();
    rawX=data.accel.x;rawY=data.accel.y;
    if(askingUndo||askingReset||M5.BtnA.isPressed()||game.phase==Phase::Thinking)return;
    const int axis=tilt.mapped(rawX,rawY,swapAxes,signX,signY,millis());
    if(!axis)return;
    if(axis==-2){boardView=true;drawUI();resetTilt();return;}
    if(axis==2){cancelAction();return;}
    if(game.phase==Phase::Reply){game.press();manual=false;}
    if(game.phase!=Phase::Select || boardView)return;
    if(!manual)manual=true;
    else game.advance(axis);
    drawUI();
}
