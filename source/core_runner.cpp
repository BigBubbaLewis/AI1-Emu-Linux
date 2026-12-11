// SPDX-License-Identifier: MIT - AI1 Emu contributors, 2026.
// Built once per core; cores with different licenses are never linked together.
// Arguments: <game> <data root> <platform> [play|resume] [cover path]
#ifdef __SWITCH__
#include <switch.h>
#else
#include "host_switch.h"
#endif
#include <SDL.h>
#include <libretro.h>
#include "platform_library.h"
#include "safe_file.h"
#include "dual_screen.h"
#include "safe_file.h"
#include "core_status.h"
#include "safe_file.h"
#include "game_session.h"
#include "safe_file.h"
#include "cpu_boost.h"
#include "runner_stats.h"
#include "audio_resample.h"
#ifdef __SWITCH__
static AudioResampler switchRate;static double switchRateRatio=1;
#endif
#ifndef __SWITCH__
#include "desktop_pacing.h"
#include "desktop_overlay.h"
static DesktopPacer pacer;static PerfOverlay perf;static SDL_Texture* crisp=nullptr;static int crispW=0,crispH=0;
#endif
#include "safe_file.h"
#include <filesystem>
#include <fstream>
#include <memory>
#include <vector>
#include <map>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cmath>
namespace fs=std::filesystem;
static SDL_Renderer* renderer;static SDL_Texture* texture;static SDL_AudioDeviceID audio;static PadState padState,abortPad;
static uint64_t held;static unsigned pixel=RETRO_PIXEL_FORMAT_0RGB1555;static Platform platform=Platform::Unknown;
static std::string root,systemDir,saveDir,prefix;static std::map<std::string,std::string> options;
static bool quit=false,touch=false,running=false,suppressPresent=false;static float touchX=128,touchY=96;static int layout=0;static double fps=60,aspect=0;
static CpuBoost boost;static bool dsThreaded=true;static unsigned frameW=0,frameH=0;static GameSession* session=nullptr;static std::vector<int16_t> audioScratch;
static std::string logPath,abortError;static Uint64 frameStarted=0,lastAbortPoll=0;
static void logMessage(enum retro_log_level,const char* fmt,...){FILE* f=logPath.empty()?nullptr:fopen(logPath.c_str(),"a");if(!f)return;va_list args;va_start(args,fmt);vfprintf(f,fmt,args);va_end(args);fclose(f);}
static unsigned audioRate=0;
static void openAudio(unsigned rate){if(audio){SDL_CloseAudioDevice(audio);audio=0;}SDL_AudioSpec audioSpec{};audioSpec.freq=int(rate);audioSpec.format=AUDIO_S16SYS;audioSpec.channels=2;audioSpec.samples=1024;audio=SDL_OpenAudioDevice(nullptr,0,&audioSpec,nullptr,0);if(audio)SDL_PauseAudioDevice(audio,0);audioRate=rate;
#ifndef __SWITCH__
 pacer.target=uint32_t(double(rate)*4*0.064);
#endif
}
static void phase(const char* title){logMessage(RETRO_LOG_INFO,"%llu ms: %s\n",(unsigned long long)SDL_GetTicks64(),title);coreStatus(renderer,title);}
extern "C" bool ai1CoreAbortRequested(){
 if(quit)return true;Uint64 now=SDL_GetTicks64();if(now-lastAbortPoll<16)return false;lastAbortPoll=now;
 // Separate state keeps these checks from consuming save/load button edges.
 // While loading, + and - together cancel; once the game runs they open the menu instead.
 padUpdate(&abortPad);auto abortHeld=padGetButtons(&abortPad);
 if((!running&&(abortHeld&(HidNpadButton_Plus|HidNpadButton_Minus))==(HidNpadButton_Plus|HidNpadButton_Minus))||!appletMainLoop()){quit=true;return true;}
 if(frameStarted&&now-frameStarted>5000){abortError="DS frame timed out. See logs/core-nds.log (or core-dsi.log).";quit=true;logMessage(RETRO_LOG_ERROR,"Frame exceeded five seconds; cooperative abort requested\n");return true;}
 return false;
}
static void definitions(const retro_core_option_definition* defs){if(defs)for(auto* d=defs;d->key;++d)if(d->default_value)options[d->key]=d->default_value;}
static void definitions2(const retro_core_option_v2_definition* defs){if(defs)for(auto* d=defs;d->key;++d)if(d->default_value)options[d->key]=d->default_value;}
static bool environment(unsigned command,void* data){switch(command){
 case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:static_cast<retro_log_callback*>(data)->log=logMessage;return true;
 case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:*static_cast<unsigned*>(data)=2;return true;
 case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:definitions(static_cast<retro_core_option_definition*>(data));return true;
 case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:definitions(static_cast<retro_core_options_intl*>(data)->us);return true;
 case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:definitions2(static_cast<retro_core_options_v2*>(data)->definitions);return true;
 case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:definitions2(static_cast<retro_core_options_v2_intl*>(data)->us->definitions);return true;
 case RETRO_ENVIRONMENT_SET_VARIABLES:{auto* v=static_cast<retro_variable*>(data);for(;v&&v->key;++v){std::string value=v->value?v->value:"";auto at=value.find(';');if(at!=std::string::npos){value=value.substr(at+1);while(!value.empty()&&value.front()==' ')value.erase(0,1);options[v->key]=value.substr(0,value.find('|'));}}return true;}
 case RETRO_ENVIRONMENT_GET_VARIABLE:{auto* v=static_cast<retro_variable*>(data);const char* fixed=nullptr;
  if(!strcmp(v->key,"melonds_screen_layout"))fixed="Top/Bottom";else if(!strcmp(v->key,"melonds_screen_gap"))fixed="0";else if(!strcmp(v->key,"melonds_touch_mode"))fixed="Touch";else if(!strcmp(v->key,"melonds_opengl_renderer"))fixed="disabled";else if(!strcmp(v->key,"melonds_boot_directly"))fixed="enabled";else if(!strcmp(v->key,"melonds_console_mode"))fixed=platform==Platform::DSi?"DSi":"DS";
  else if(!strcmp(v->key,"melonds_threaded_renderer"))fixed=dsThreaded?"enabled":"disabled";
  else if(!strcmp(v->key,"genesis_plus_gx_system_hw"))fixed=platform==Platform::GameGear?"game gear":platform==Platform::MasterSystem?"master system":platform==Platform::SegaCD?"auto":"mega drive / genesis";
  if(fixed){v->value=fixed;return true;}auto it=options.find(v->key);v->value=it==options.end()?nullptr:it->second.c_str();return v->value!=nullptr;}
 case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:*static_cast<bool*>(data)=false;return true;
 case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:*static_cast<const char**>(data)=systemDir.c_str();return true;
 case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:*static_cast<const char**>(data)=saveDir.c_str();return true;
 case RETRO_ENVIRONMENT_GET_CAN_DUPE:*static_cast<bool*>(data)=true;return true;
 case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:*static_cast<int*>(data)=3;return true;
 case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:pixel=*static_cast<unsigned*>(data);return pixel<=RETRO_PIXEL_FORMAT_RGB565;
 case RETRO_ENVIRONMENT_SET_GEOMETRY:aspect=static_cast<retro_game_geometry*>(data)->aspect_ratio;return true;
 case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:{auto* av=static_cast<retro_system_av_info*>(data);aspect=av->geometry.aspect_ratio;fps=av->timing.fps;
  // Some games change the core's sample rate after starting (mGBA follows the GBA's sound
  // resolution: Pokemon Emerald switches from 32768 Hz to 65536 Hz). Playing the
  // new rate on a device opened at the old one made sound pile up and be cut every half second.
  // Sound is converted to the open device's rate (reopening the device stalled for seconds under WSLg).
  if(audio&&av->timing.sample_rate>1000){unsigned rate=unsigned(av->timing.sample_rate+.5);
#ifdef __SWITCH__
   double ratio=double(audioRate)/rate;if(std::fabs(ratio-switchRateRatio)>1e-9){logMessage(RETRO_LOG_INFO,"Audio rate changed: core %u Hz, device %u Hz\n",rate,audioRate);switchRateRatio=ratio;}
#else
   double ratio=double(audioRate)/rate;if(std::fabs(ratio-pacer.rateRatio)>1e-9){logMessage(RETRO_LOG_INFO,"Audio rate changed: core %u Hz, device %u Hz\n",rate,audioRate);pacer.rateRatio=ratio;}
#endif
  }
  return true;}
 case RETRO_ENVIRONMENT_SHUTDOWN:quit=true;return true;
 default:return false;
}}
static void drawGameFrame(){
 SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);if(!texture)return;
 if(isDualScreen(platform)&&frameH==frameW*3/2){auto rect=dualScreenLayout(layout);SDL_Rect top{0,0,int(frameW),int(frameH/2)},bottom{0,int(frameH/2),int(frameW),int(frameH/2)};SDL_RenderCopy(renderer,texture,&top,&rect.top);SDL_RenderCopy(renderer,texture,&bottom,&rect.bottom);if(!session||!session->menuOpen()){int x=rect.bottom.x+int(touchX*rect.bottom.w/256),y=rect.bottom.y+int(touchY*rect.bottom.h/192);SDL_SetRenderDrawColor(renderer,255,80,90,255);SDL_RenderDrawLine(renderer,x-6,y,x+6,y);SDL_RenderDrawLine(renderer,x,y-6,x,y+6);}return;}
 SDL_Rect dst=session?session->gameRect(int(frameW),int(frameH),aspect):SDL_Rect{0,0,1280,720};
 if(session)SDL_SetTextureScaleMode(texture,session->scaleMode());
 #ifndef __SWITCH__
 if(session&&session->gameplay().look==4&&frameH){float sx=1,sy=1;SDL_RenderGetScale(renderer,&sx,&sy);int k=std::clamp(int(std::ceil(dst.h*sy/frameH)),1,8);int cw=int(frameW)*k,ch=int(frameH)*k;
  if(!crisp||cw!=crispW||ch!=crispH){if(crisp)SDL_DestroyTexture(crisp);crisp=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,cw,ch);crispW=cw;crispH=ch;if(crisp)SDL_SetTextureScaleMode(crisp,SDL_ScaleModeLinear);}
  if(crisp&&SDL_SetRenderTarget(renderer,crisp)==0){SDL_SetTextureScaleMode(texture,SDL_ScaleModeNearest);SDL_RenderCopy(renderer,texture,nullptr,nullptr);SDL_SetRenderTarget(renderer,nullptr);SDL_RenderCopy(renderer,crisp,nullptr,&dst);return;}}
#endif
 SDL_RenderCopy(renderer,texture,nullptr,&dst);if(session)session->drawLook(dst,int(frameH));
}
static void videoFrame(const void* data,unsigned w,unsigned h,size_t pitch);
static void video(const void* data,unsigned w,unsigned h,size_t pitch){
#ifndef __SWITCH__
 double started=runner_stats::now();videoFrame(data,w,h,pitch);runner_stats::get().videoMs.push_back(float((runner_stats::now()-started)*1000));
#else
 videoFrame(data,w,h,pitch);
#endif
}
// A null frame means "same picture as last time" (cores that dupe frames, such as PCSX ReARMed):
// the last picture is shown again, so frames keep an even rhythm and the menu hint stays live.
static void videoFrame(const void* data,unsigned w,unsigned h,size_t pitch){if(data==RETRO_HW_FRAME_BUFFER_VALID||(!data&&!texture))return;if(data){static unsigned lastPixel=99;if(w!=frameW||h!=frameH||pixel!=lastPixel){if(texture)SDL_DestroyTexture(texture);texture=SDL_CreateTexture(renderer,pixel==RETRO_PIXEL_FORMAT_RGB565?SDL_PIXELFORMAT_RGB565:pixel==RETRO_PIXEL_FORMAT_XRGB8888?SDL_PIXELFORMAT_ARGB8888:SDL_PIXELFORMAT_ARGB1555,SDL_TEXTUREACCESS_STREAMING,w,h);frameW=w;frameH=h;lastPixel=pixel;}if(!texture)return;SDL_UpdateTexture(texture,nullptr,data,int(pitch));
 if(session)session->captureFrame(data,w,h,pitch,pixel);}if(suppressPresent)return;drawGameFrame();if(session)session->drawOverlay();
#ifndef __SWITCH__
 perf.presented(fps);if(session&&host::statsOverlay())perf.draw(session->painter(),renderer,pacer.vsync?"vsync":"timer");
#endif
 SDL_RenderPresent(renderer);RUNNER_STAT(runner_stats::present());}
static size_t audioFrames=0;
static size_t samples(const int16_t* data,size_t n){audioFrames+=n;float gain=session?session->audioScale():1.f;if(audio&&gain>0){RUNNER_STAT(if(running&&SDL_GetQueuedAudioSize(audio)==0)runner_stats::get().underruns++);if(SDL_GetQueuedAudioSize(audio)>96000){RUNNER_STAT(runner_stats::get().overflows++;runner_stats::get().clearedBytes+=SDL_GetQueuedAudioSize(audio));SDL_ClearQueuedAudio(audio);}
#ifndef __SWITCH__
 size_t outFrames=n;const int16_t* block=pacer.resample(data,n,pacer.factor(SDL_GetQueuedAudioSize(audio)),outFrames);if(gain<.999f){audioScratch.assign(block,block+outFrames*2);for(auto& s:audioScratch)s=int16_t(s*gain);SDL_QueueAudio(audio,audioScratch.data(),Uint32(outFrames*4));}else SDL_QueueAudio(audio,block,Uint32(outFrames*4));{auto& st=runner_stats::get();double t=runner_stats::now();if(st.firstAudio==0)st.firstAudio=t;else st.queuedBytes+=outFrames*4;st.lastAudio=t;st.lastQueue=SDL_GetQueuedAudioSize(audio);}}return n;}
#else
 // After a mid-game sample-rate change, sound is converted to the device's rate (switchRateRatio).
 size_t outFrames=n;const int16_t* block=switchRate.process(data,n,switchRateRatio,outFrames);
 if(gain<.999f){audioScratch.assign(block,block+outFrames*2);for(auto& s:audioScratch)s=int16_t(s*gain);SDL_QueueAudio(audio,audioScratch.data(),Uint32(outFrames*4));}else SDL_QueueAudio(audio,block,Uint32(outFrames*4));}return n;}
#endif
static void sample(int16_t a,int16_t b){int16_t v[]={a,b};samples(v,1);}
static int16_t input(unsigned port,unsigned device,unsigned,unsigned id){if(port||(session&&session->menuOpen()))return 0;if(device==RETRO_DEVICE_POINTER){if(id==RETRO_DEVICE_ID_POINTER_PRESSED)return touch||(held&HidNpadButton_StickR);if(id==RETRO_DEVICE_ID_POINTER_X)return int16_t(touchX*65536/256-32768);if(id==RETRO_DEVICE_ID_POINTER_Y)return int16_t((192+touchY)*65536/384-32768);return 0;}if(device!=RETRO_DEVICE_JOYPAD)return 0;static const uint64_t keys[]={HidNpadButton_B,HidNpadButton_Y,HidNpadButton_Minus,HidNpadButton_Plus,HidNpadButton_Up,HidNpadButton_Down,HidNpadButton_Left,HidNpadButton_Right,HidNpadButton_A,HidNpadButton_X,HidNpadButton_L,HidNpadButton_R};
 // PS1: L2/R2 on ZL/ZR (quick save/load then need Minus held, as on N64).
 if(platform==Platform::PS1&&(id==RETRO_DEVICE_ID_JOYPAD_L2||id==RETRO_DEVICE_ID_JOYPAD_R2))return (held&(id==RETRO_DEVICE_ID_JOYPAD_L2?HidNpadButton_ZL:HidNpadButton_ZR))&&!(held&HidNpadButton_Minus)?1:0;
 return id<12&&(held&keys[id])?1:0;}
static std::vector<char> read(const std::string& p){std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f)return {};auto n=f.tellg();if(n<=0||n>512LL*1024*1024)return {};std::vector<char> out(static_cast<size_t>(n));f.seekg(0);f.read(out.data(),out.size());return f?std::move(out):std::vector<char>{};}
static std::vector<char> readRom(const std::string& p){
 std::ifstream f(p,std::ios::binary|std::ios::ate);if(!f){abortError="ROM could not be opened.";return {};}
 auto n=f.tellg();if(n<512||n>512LL*1024*1024){abortError="ROM size is invalid or unsupported.";return {};}
 std::vector<char> out;try{out.resize(static_cast<size_t>(n));}catch(const std::bad_alloc&){abortError="Not enough memory. Use Homebrew Menu application mode.";return {};}
 f.seekg(0);for(size_t at=0;at<out.size();){if(ai1CoreAbortRequested())return {};size_t count=std::min(size_t(1024*1024),out.size()-at);if(!f.read(out.data()+at,count)){abortError="SD card ROM read failed.";return {};}at+=count;}
 logMessage(RETRO_LOG_INFO,"ROM read complete: %zu bytes\n",out.size());return out;
}
// Swap in via safeWriteFile: a plain rename onto an existing save fails on the Switch.
static bool write(const std::string& p,const void* data,size_t n){return safeWriteFile(p,data,n);}
static void returnToLibrary(const std::string& message){if(!message.empty()){std::ofstream f(root+"launch-error.txt");f<<message;}envSetNextLoad("sdmc:/switch/ai1emu/AI1Emu.nro","sdmc:/switch/ai1emu/AI1Emu.nro");}
static uint32_t padBits(uint64_t b){static const std::pair<uint64_t,uint32_t> keys[]={{HidNpadButton_A,pad::A},{HidNpadButton_B,pad::B},{HidNpadButton_X,pad::X},{HidNpadButton_Y,pad::Y},{HidNpadButton_L,pad::L},{HidNpadButton_R,pad::R},{HidNpadButton_ZL,pad::ZL},{HidNpadButton_ZR,pad::ZR},{HidNpadButton_Plus,pad::Plus},{HidNpadButton_Minus,pad::Minus},{HidNpadButton_Up,pad::Up},{HidNpadButton_Down,pad::Down},{HidNpadButton_Left,pad::Left},{HidNpadButton_Right,pad::Right},{HidNpadButton_StickL,pad::LStick},{HidNpadButton_StickR,pad::RStick}};uint32_t bits=0;for(auto& k:keys)if(b&k.first)bits|=k.second;return bits;}
int main(int argc,char** argv){if(argc<4)return 1;std::string game=argv[1];root=argv[2];platform=static_cast<Platform>(std::atoi(argv[3]));bool resume=argc>4&&std::string(argv[4])=="resume";std::string cover=argc>5?argv[5]:"";prefix=gameSavePrefix(root,game);dsThreaded=loadGameplay(root,prefix).dsThreaded;systemDir=root+"system/"+platformInfo(platform).slug;
 // melonDS owns its SRAM internally. A unique per-game save directory prevents
 // collisions even when identical ROM filenames appear in different folders.
 saveDir=isDualScreen(platform)?prefix+".files":root+"saves/"+platformInfo(platform).slug;
 fs::create_directories(saveDir);fs::create_directories(systemDir);fs::create_directories(fs::path(prefix).parent_path());
 fs::create_directories(root+"logs");logPath=root+"logs/core-"+platformInfo(platform).slug+".log";{std::ofstream log(logPath);log<<"AI1 Emu 0.5 core launch\nPlatform: "<<platformInfo(platform).slug<<"\nROM: "<<game<<"\nData root: "<<root<<"\nApplet type: "<<int(appletGetAppletType())<<"\n";}
 if(platform==Platform::DSi){for(const char* name:{"dsi_bios7.bin","dsi_bios9.bin","dsi_firmware.bin","dsi_nand.bin"})if(!fs::exists(systemDir+"/"+name)){returnToLibrary("DSi requires your own BIOS, firmware and NAND in system/dsi. DSi states are unsupported.");return 1;}}
 if(platform==Platform::SegaCD){bool bios=false;for(const char* name:{"bios_CD_U.bin","bios_CD_E.bin","bios_CD_J.bin"})bios=bios||fs::exists(systemDir+"/"+name);if(!bios){returnToLibrary("Sega CD needs your own BIOS in system/segacd/: bios_CD_U.bin (US), bios_CD_E.bin (Europe) or bios_CD_J.bin (Japan).");return 1;}}
 padConfigureInput(1,HidNpadStyleSet_NpadStandard);padInitializeDefault(&padState);padInitializeDefault(&abortPad);hidInitializeTouchScreen();
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)!=0){returnToLibrary("Core could not initialize SDL.");return 1;}
 SDL_Window* window=SDL_CreateWindow("AI1 Emu",0,0,1280,720,0);
#ifdef __SWITCH__
 renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED);
#else
 renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);if(!renderer)renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED);
#endif
 if(!renderer){returnToLibrary("Core could not create video output.");SDL_Quit();return 1;}SDL_RenderSetLogicalSize(renderer,1280,720);
 if(R_FAILED(romfsInit()))logMessage(RETRO_LOG_WARN,"No RomFS: the menu uses the fallback font\n");
 phase("INITIALIZING CORE");
 retro_set_environment(environment);retro_set_video_refresh(video);retro_set_audio_sample(sample);retro_set_audio_sample_batch(samples);retro_set_input_poll([]{});retro_set_input_state(input);retro_init();retro_set_controller_port_device(0,RETRO_DEVICE_JOYPAD);
 retro_system_info coreInfo{};retro_get_system_info(&coreInfo);std::vector<char> rom;phase("READING ROM");if(!coreInfo.need_fullpath)rom=readRom(game);retro_game_info info{game.c_str(),rom.empty()?nullptr:rom.data(),rom.size(),nullptr};
 phase("LOADING GAME");bool loaded=false;try{loaded=!quit&&abortError.empty()&&(coreInfo.need_fullpath||!rom.empty())&&retro_load_game(&info);}catch(const std::bad_alloc&){abortError="Not enough memory to load this game. Use full-memory application mode.";}catch(const std::exception& e){abortError="Core startup failed. See its log.";logMessage(RETRO_LOG_ERROR,"Exception: %s\n",e.what());}std::string failure;
 if(loaded)phase("STARTING GAME");
 if(loaded){auto ram=read(newestSave(prefix+".sav"));size_t n=retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);void* data=retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);if(data&&!ram.empty()&&ram.size()<=n)memcpy(data,ram.data(),ram.size());retro_system_av_info av{};retro_get_system_av_info(&av);aspect=av.geometry.aspect_ratio;fps=av.timing.fps>1?av.timing.fps:60;openAudio(unsigned(av.timing.sample_rate));
 auto persist=[&]{size_t size=retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);void* ptr=retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);if(ptr&&size&&!write(prefix+".sav",ptr,size))failure="Game save write failed. Check free SD space.";};
 CoreHooks hooks;hooks.serializeSize=[]{return retro_serialize_size();};hooks.serialize=[](void* d,size_t s){return retro_serialize(d,s);};hooks.unserialize=[](const void* d,size_t s){return retro_unserialize(d,s);};hooks.reset=[]{retro_reset();};hooks.cheatReset=[]{retro_cheat_reset();};hooks.cheatSet=[](unsigned i,bool on,const char* c){retro_cheat_set(i,on,c);};
 SessionOptions opt;opt.dualScreen=isDualScreen(platform);opt.setBoost=[](bool on){boost.set(on);};
 // Disc consoles: save states are several MB, too large to keep one per frame for rewind.
 if(platform==Platform::PS1||platform==Platform::SegaCD)opt.rewind=false;
 if(platform==Platform::PS1)opt.triggerButtons=true;
 if(opt.dualScreen){opt.hotkeys=false;opt.rewind=false;opt.screenModes=false;opt.looks=false;opt.dsLayout=&layout;opt.cheatsNote="";}
 if(platform==Platform::DSi){opt.states=false;opt.statesNote="DSi save states are not supported by this emulator. Your game's own saves still work.";}
 GameSession menu(renderer,root,game,platform,prefix,cover,hooks,opt);session=&menu;running=true;
#ifndef __SWITCH__
 // Cheat names and codes are typed into a text box drawn over the menu.
 previewKeyboard=[](const std::string& guide,const std::string& initial,std::string& out){return session&&desktop::textEntry(session->painter(),[]{session->drawMenu(drawGameFrame);},guide,initial,out);};
#endif
RUNNER_STAT(runner_stats::get().expectedGapMs=1000.0/fps);
#ifndef __SWITCH__
 pacer.start(window,renderer,fps,unsigned(av.timing.sample_rate));if(!pacer.vsync)SDL_RenderSetVSync(renderer,0);logMessage(RETRO_LOG_INFO,"Pacing: %s (%s), display %.2f Hz, game %.3f fps\n",pacer.vsync?"vsync":"timer",pacer.reason,pacer.screenHz,fps);
#endif
 if(resume)menu.loadSlot(0,true);
 auto stamp=std::to_string(std::time(nullptr));write(prefix+".lastplayed",stamp.data(),stamp.size());double next=double(SDL_GetPerformanceCounter())/SDL_GetPerformanceFrequency();unsigned frames=0;double inputTime=next;uint64_t lastHeld=0;
 while(appletMainLoop()&&!quit){double tick=double(SDL_GetPerformanceCounter())/SDL_GetPerformanceFrequency();float cursorStep=float(std::min(.05,tick-inputTime))*150.f;inputTime=tick;padUpdate(&padState);held=padGetButtons(&padState);uint64_t down=held&~lastHeld;lastHeld=held;
  bool cornerTap=false;SDL_Event e;while(SDL_PollEvent(&e)){if(e.type==SDL_FINGERUP)touch=false;if(menu.menuOpen())continue;if(isDualScreen(platform)&&(e.type==SDL_FINGERDOWN||e.type==SDL_FINGERMOTION)){auto rect=dualScreenLayout(layout);touch=bottomScreenPoint(rect.bottom,e.tfinger.x*1280,e.tfinger.y*720,touchX,touchY);}else if(!isDualScreen(platform)&&e.type==SDL_FINGERDOWN&&e.tfinger.x>.91f&&e.tfinger.y<.17f)cornerTap=true;}
  boost.keep();if(!menu.update(padBits(held),padBits(down),cornerTap))break;
  if(menu.menuOpen()){if(audio)SDL_ClearQueuedAudio(audio);menu.drawMenu(drawGameFrame);SDL_RenderPresent(renderer);SDL_Delay(12);next=double(SDL_GetPerformanceCounter())/SDL_GetPerformanceFrequency();continue;}
  if(isDualScreen(platform)){if(down&HidNpadButton_StickL){layout=(layout+1)%3;touch=false;}auto stick=padGetStickPos(&padState,1);if(std::abs(stick.x)>5000)touchX=std::clamp(touchX+stick.x/32768.f*cursorStep,0.f,255.f);if(std::abs(stick.y)>5000)touchY=std::clamp(touchY-stick.y/32768.f*cursorStep,0.f,191.f);}
  double now=double(SDL_GetPerformanceCounter())/SDL_GetPerformanceFrequency();
#ifdef __SWITCH__
  if(now<next){SDL_Delay(1);continue;}
#else
  // vsync mode: presenting waits for the screen, so only a safety floor applies here. Timer mode:
  // sleep in 1 ms steps until the last 1.5 ms, then poll, so frames start on time.
  if(now<next){if(next-now>.0015)SDL_Delay(1);continue;}
#endif
  int count=menu.framesThisLoop();for(int i=0;i<count;++i){suppressPresent=i+1<count;frameStarted=SDL_GetTicks64();RUNNER_STAT(runner_stats::get().runStart=runner_stats::now());retro_run();RUNNER_STAT(runner_stats::run(runner_stats::now()-runner_stats::get().runStart));
#ifndef __SWITCH__
 perf.ranFrame((runner_stats::now()-runner_stats::get().runStart)*1000);
#endif
frameStarted=0;menu.afterFrame();if(frames<2)logMessage(RETRO_LOG_INFO,"Frame %u returned\n",frames);if(++frames%300==0)persist();}suppressPresent=false;
#ifdef __SWITCH__
  next+=1.0/fps;
#else
  pacer.afterFrame(renderer);
  if(pacer.vsync)next=now+pacer.minimumGap();else next+=pacer.interval(audio?SDL_GetQueuedAudioSize(audio):0);
#endif
  if(now-next>.15){RUNNER_STAT(runner_stats::get().resyncs++);next=now+1.0/fps;}
#ifndef __SWITCH__
  // Desktop test hook: AI1EMU_TEST_FRAMES=N plays N frames, saves the last one to logs/test-<console>.bmp and exits.
  {static const unsigned testFrames=[]{const char* v=std::getenv("AI1EMU_TEST_FRAMES");return v?unsigned(std::atoi(v)):0u;}();
   if(testFrames&&frames>=testFrames){drawGameFrame();if(session&&host::statsOverlay())perf.draw(session->painter(),renderer,pacer.vsync?"vsync":"timer");if(SDL_Surface* s=SDL_CreateRGBSurfaceWithFormat(0,1280,720,32,SDL_PIXELFORMAT_ARGB8888)){if(SDL_RenderReadPixels(renderer,nullptr,s->format->format,s->pixels,s->pitch)==0)SDL_SaveBMP(s,(root+"logs/test-"+platformInfo(platform).slug+".bmp").c_str());SDL_FreeSurface(s);}logMessage(RETRO_LOG_INFO,"Test frames done: %u, audio frames: %zu, audio device: %s\n",frames,audioFrames,audio?"open":"none");break;}}
#endif
 }RUNNER_STAT(runner_stats::report([](auto... a){logMessage(RETRO_LOG_INFO,a...);},renderer,fps,int(audioRate)));menu.finish(true);boost.set(false);session=nullptr;running=false;persist();if(failure.empty())backupSave(prefix);retro_unload_game();}else if(!quit)failure="Game could not be loaded. Check firmware and logs/core-"+std::string(platformInfo(platform).slug)+".log";
 if(!abortError.empty())failure=abortError;logMessage(RETRO_LOG_INFO,"Exiting core: %s\n",failure.c_str());
 retro_deinit();if(audio)SDL_CloseAudioDevice(audio);if(texture)SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();romfsExit();returnToLibrary(failure);return loaded?0:1;
}
