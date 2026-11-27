#include "rh/session.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace rh {
namespace {constexpr float tau=6.2831855f;constexpr unsigned max_stage=10921; // guard 16-bit 6*stage+4
std::uint32_t score32(std::int64_t n){return static_cast<std::uint32_t>(std::clamp(n,std::int64_t(0),std::int64_t(0xffffffffu)));}
}
void TitleMenu::configure(std::uint16_t stage,unsigned selected){max_=stage>=11?std::min(50u,(unsigned(stage)-1)/10*10):0;selected_=std::min(max_,selected/10*10);idle_=0;}
std::optional<GameSlot> TitleMenu::choose(unsigned b){idle_=0;switch(b){case 0:return GameSlot::game;case 1:return GameSlot::replay;case 2:return GameSlot::options;case 3:return GameSlot::exit;case 4:selected_=selected_>=10?selected_-10:0;break;case 5:selected_=std::min(max_,selected_+10);break;}return std::nullopt;}
std::optional<GameSlot> TitleMenu::idle(float dt,bool input){if(input)idle_=0;else if(std::isfinite(dt)&&dt>0)idle_+=dt;if(idle_>16){idle_=0;return GameSlot::demo;}return std::nullopt;}
StagePlan StagePlan::for_stage(unsigned s){s=std::clamp(s,1u,max_stage);return {s,6*s+4,std::min(6u,s/5+2)};}
unsigned StagePlan::formation_size(unsigned rem)const{if(!rem)return 0;rem=std::min(rem,total);const double factor=2.0-2.0*rem/total;return factor<=1?std::max(1u,static_cast<unsigned>(rem*factor)):rem;}
int stage_bonus(unsigned enemies,int initial,int current){const auto diff=(std::int64_t(initial)-current)/60;return static_cast<int>(std::clamp<std::int64_t>(1000*(3*std::int64_t(enemies)-diff),0,50000));}
void WaveController::begin(EntityManager& m,unsigned stage,MsvcRandom& rng,float arena){plan_=StagePlan::for_stage(stage);remaining_=plan_.total;elapsed_=0;arena_=arena;slots_={};float a=rng.unit()*tau;const float step=tau/plan_.slots;for(unsigned i=0;i<plan_.slots;++i,a+=step){slots_[i].angle=a;spawn(m,i,rng);}}
void WaveController::spawn(EntityManager& m,unsigned i,MsvcRandom& rng){auto& slot=slots_[i];if(!remaining_)return;const float a=slot.angle+rng.unit()*(tau/plan_.slots)*.6f;const float r=arena_*.3f+rng.unit()*arena_*.4f;const float rotation=rng.unit()*tau;CoreSpawn init{plan_.formation_size(remaining_),0,i};slot.core=m.spawn(0x2000,heading(a,r),rotation,nullptr,reinterpret_cast<std::uintptr_t>(&init));slot.generation=slot.core?slot.core->generation():0;remaining_-=std::min(remaining_,init.created);}
void WaveController::update(EntityManager& m,float dt,MsvcRandom& rng){if(!remaining_)return;elapsed_+=dt;if(elapsed_<1)return;elapsed_=0;if(m.pool_count(1)>=plan_.slots)return;for(unsigned i=0;i<plan_.slots;++i){auto& s=slots_[i];if(!s.core||!s.core->active()||s.core->generation()!=s.generation){spawn(m,i,rng);break;}}}
GameSession::GameSession(SessionOutput* o):output_(o),effects_(*this,*this),combat_(*this,effects_),player_(*this,combat_),collision_(player_,combat_,*this,*this),manager_(collision_){}
bool GameSession::start_live(unsigned stage,const Options& options,std::uint32_t seed){return start(stage,options,seed,nullptr);}
bool GameSession::start_replay(const ReplayFile& r){const auto bounded=[](Vec2 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::abs(v.x)<=100000.f&&std::abs(v.y)<=100000.f;};
    if(encode_replay(r).empty()||r.header.stage>max_stage||r.header.remaining_ticks<0||r.header.remaining_ticks>14400||!bounded(r.header.player.position)||!bounded(r.header.player.velocity))return false;
    Options o=save_.options;o.radius_setting=static_cast<std::int16_t>(std::min<unsigned>(320,r.header.gesture_threshold));const ReplayFile copy=r;return start(copy.header.stage,o,copy.header.seed,&copy);}
bool GameSession::start(unsigned stage,const Options& o,std::uint32_t seed,const ReplayFile* r){if(!stage||stage>max_stage)return false;if(manager_.root())manager_.reset();else if(manager_.initialize()<0)return false;options_=o;normalize_options(options_);status_={};status_.phase=SessionPhase::ready;status_.stage=status_.start_stage=stage;status_.replay=r!=nullptr;registered_=false;clock_=0;completed_.clear();recording_.reset();incoming_.reset();router_.live();collision_.score.reset();collision_.settings.score_popups=options_.byte11>=50;rng_.seed(seed);background_.reset(rng_);frame_={};frame_.gesture_threshold=r?float(r->header.gesture_threshold):float(options_.radius_setting);PlayerSpawn spawn{};if(r){incoming_=*r;spawn=r->header.player;status_.remaining_ticks=r->header.remaining_ticks;collision_.score.points=r->header.points;}
    auto* p=manager_.spawn(0x1000,spawn.position,0,nullptr,reinterpret_cast<std::uintptr_t>(&spawn));if(!p){status_.phase=SessionPhase::idle;return false;}manager_.set_player(p);player_.player.camera.center_on(spawn.position,1);manager_.finish_frame();begin_stage();sync_stats();return true;}
void GameSession::begin_stage(){status_.phase=SessionPhase::ready;overlay_phase_=0;overlay_time_=overlay_height_=overlay_scroll_=0;status_.message="READY";status_.hud_motion.clear_penalty();status_.stage_start_ticks=status_.remaining_ticks;status_.bonus=0;defeated_baseline_=collision_.score.defeated;collision_.score.combos.reset();manager_.flags=(manager_.flags&~12u)|8u;recording_.reset();
    if(incoming_){rng_.seed(incoming_->header.seed);router_.playback(incoming_->samples);incoming_.reset();}
    else if(options_.flag0){ReplayHeader h;h.seed=rng_.next();h.gesture_threshold=static_cast<std::uint16_t>(frame_.gesture_threshold);h.stage=static_cast<std::uint16_t>(status_.stage);h.remaining_ticks=status_.remaining_ticks;h.points=score32(collision_.score.points);h.player=player_.player.snapshot(*manager_.player());rng_.seed(h.seed);router_.record(replay_max_samples);recording_=h;}else router_.live();
    wave_.begin(manager_,status_.stage,rng_);status_.total_enemies=wave_.plan().total;sync_stats();}
void GameSession::complete_stage_recording(){if(recording_&&router_.mode()==1)completed_.push_back({*recording_,router_.samples()});recording_.reset();if(!status_.replay)router_.live();}
void GameSession::stop_combat(){manager_.flags&=~4u;if(auto* p=manager_.player())player_.player.disable(manager_,*p);complete_stage_recording();}
void GameSession::adjust_time(){const int change=std::clamp(status_.pending_ticks,-19,19);status_.remaining_ticks=std::clamp(status_.remaining_ticks+change,0,14400);status_.pending_ticks-=change;}
void GameSession::sync_stats(){status_.message_height=overlay_height_;status_.message_scroll=overlay_scroll_;status_.points=score32(collision_.score.points);status_.defeated=collision_.score.defeated;status_.remaining_enemies=status_.total_enemies-std::min(status_.total_enemies,status_.defeated-defeated_baseline_);}
void GameSession::on_hit(Entity&){background_.hit();status_.hud_motion.hit();++status_.hits;status_.pending_ticks=std::max(-14400,status_.pending_ticks-600);}
void GameSession::enter_over(){status_.hud_motion.clear_penalty();status_.phase=SessionPhase::game_over;overlay_time_=overlay_height_=0;overlay_phase_=0;status_.message="GAME OVER";}
void GameSession::end_run(){if(registered_||status_.replay)return;registered_=true;sync_stats();HighScore h;h.points=status_.points;h.start_stage=static_cast<std::uint16_t>(status_.start_stage);h.end_stage=static_cast<std::uint16_t>(status_.stage);h.elapsed_ticks=status_.elapsed_ticks;h.defeated=status_.defeated;h.hits=static_cast<std::uint16_t>(status_.hits);save_.add_run(h,status_.remaining_ticks<=0);}
void GameSession::apply_live_options(Options o){
    if(status_.replay)return;
    normalize_options(o);
    if(recording_&&(!o.flag0||o.radius_setting!=options_.radius_setting)){
        recording_.reset();router_.live();
    }
    options_=o;frame_.gesture_threshold=float(o.radius_setting);
    collision_.settings.score_popups=o.byte11>=50;
}
void GameSession::finish(){if(status_.phase==SessionPhase::idle||status_.phase==SessionPhase::finished)return;recording_.reset();router_.disable();end_run();status_.phase=SessionPhase::finished;status_.paused=false;status_.message={};manager_.reset();}
bool GameSession::submit_name(std::string_view name){if(status_.phase!=SessionPhase::name_entry||name.size()>3)return false;HighScore h;for(std::size_t i=0;i<name.size();++i){if(name_characters.find(name[i])==std::string_view::npos)return false;h.name[i]=name[i];}h.points=status_.points;h.start_stage=static_cast<std::uint16_t>(status_.start_stage);h.end_stage=static_cast<std::uint16_t>(status_.stage);h.elapsed_ticks=status_.elapsed_ticks;h.defeated=status_.defeated;h.hits=static_cast<std::uint16_t>(status_.hits);save_.insert(h);finish();return true;}
void GameSession::update_overlay(float dt){overlay_time_+=dt;switch(status_.phase){case SessionPhase::ready:
        switch(overlay_phase_){case 0:overlay_height_=std::min(48.f,overlay_height_+dt*320);if(overlay_height_>=48){overlay_phase_=1;overlay_time_=0;}break;
        case 1:if(overlay_time_>=1){overlay_phase_=2;overlay_time_=0;status_.message="READY";}break;
        case 2:overlay_scroll_=std::min(48.f,overlay_scroll_+dt*320);if(overlay_time_>=1){overlay_phase_=3;overlay_time_=0;status_.message="GO!";}break;
        case 3:overlay_scroll_=std::min(96.f,overlay_scroll_+dt*320);if(overlay_time_>=.3f)overlay_phase_=4;break;
        case 4:overlay_height_=std::max(0.f,overlay_height_-dt*320);if(overlay_height_<=0){status_.phase=SessionPhase::active;status_.message={};manager_.flags=(manager_.flags&~12u)|4u;if(auto* p=manager_.player())player_.player.enable(*p);}break;}break;
    case SessionPhase::clear:if(overlay_phase_==0){overlay_height_=std::min(48.f,overlay_height_+dt*320);if(overlay_height_>=48){overlay_phase_=1;overlay_time_=0;}}else if(overlay_phase_==1){if(overlay_time_>=2)overlay_phase_=2;}else{overlay_height_=std::max(0.f,overlay_height_-dt*320);if(overlay_height_<=0){manager_.kill_mask(0x40000);if(status_.replay||status_.stage>max_stage)finish();else begin_stage();}}break;
    case SessionPhase::game_over:if(overlay_phase_==0){overlay_height_=std::min(48.f,overlay_height_+dt*320);if(overlay_height_>=48){overlay_phase_=1;overlay_time_=0;}}else if(overlay_time_>=3){if(!status_.replay&&save_.qualifies(status_.points)){status_.phase=SessionPhase::name_entry;status_.message="PLEASE ENTER YOUR NAME";}else finish();}break;default:break;}}
void GameSession::step(const MouseFrame& mouse,float dt,std::uint16_t ticks){if(status_.phase==SessionPhase::idle||status_.phase==SessionPhase::finished)return;if(!std::isfinite(dt)||dt<0)return;dt=std::min(dt,1.f);if(options_.flag1&&(mouse.pressed&2))status_.paused=!status_.paused;if(status_.paused||status_.phase==SessionPhase::name_entry)return;clock_+=ticks;adjust_time();
    if(status_.phase==SessionPhase::active){status_.elapsed_ticks+=ticks;wave_.update(manager_,dt,rng_);if(wave_.complete(manager_)){stop_combat();status_.bonus=stage_bonus(status_.total_enemies,status_.stage_start_ticks,status_.remaining_ticks);status_.pending_ticks+=2400;++status_.stage;status_.phase=SessionPhase::clear;status_.hud_motion.clear_penalty();status_.message="STAGE CLEAR";overlay_phase_=0;overlay_height_=overlay_time_=0;}else{status_.remaining_ticks=std::max(0,status_.remaining_ticks-int(ticks));if(!status_.remaining_ticks){stop_combat();enter_over();}}}
    frame_.dt=dt;frame_.remaining_time=status_.remaining_ticks;frame_.input=router_.poll(mouse);collision_.settings.clock_ticks=clock_;background_.update(dt,rng_);status_.hud_motion.update(status_.remaining_enemies,ticks);update_overlay(dt);if(status_.phase==SessionPhase::finished)return;
    for(auto& h:manager_.hits)h.reset();
    manager_.update();manager_.finish_frame();sync_stats();}
void GameSession::draw(){if(status_.phase==SessionPhase::idle||status_.phase==SessionPhase::finished)return;manager_.draw();if(output_)output_->hud(status_);}
}
