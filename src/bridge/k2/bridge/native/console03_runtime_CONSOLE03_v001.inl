// CONSOLE03 source only. Called solely from DEVCON's existing game-thread safe point.
#include "console03_native_CONSOLE03_v001.inl"
bool console03_ready=false,console03_enabled=false,console03_handlers_reported=false;
struct Console03Lease {
 devcon_native::Position scope;uintptr_t identity=0;
 kja_console03::RefillClock fp,heal;
 bool bonus=false,restore=false;int prior=0,applied=0;
};
Console03Lease console03_lease;
void console03_result(const std::string& s){
 std::string clean=s;for(char& c:clean)if(static_cast<unsigned char>(c)<32)c=' ';
 devcon_print("CONSOLE03 "+clean);
}
bool console03_active(){return console03_enabled&&devcon_cfg.enabled&&console02_active()&&!console03_native::faulted&&!consolefix2_native::faulted;}
void console03_configure(){
 if(console03_ready)return;console03_ready=true;wchar_t ini[MAX_PATH]{};path(ini,L"kja_bridge.ini");
 log("CONSOLEFIX2 config source_v001 quiet_native=%d item_HideMessage=1 xp_update=0 spawn_search=front_rings_25m modal_queue=1 save_ops=0",int(consolefix2_native::qualified()));
 const bool opt=GetPrivateProfileIntW(L"kja",L"console03",1,ini)!=0;
 console03_enabled=opt&&console02_active()&&!strcmp(measured_exe_sha,EXPECTED_SHA)&&console03_native::code();
 kja_testkit_native::Vm vm{};unsigned count=0;std::string refused;
 if(kja_testkit_native::open(vm)==kja_testkit_native::Open::ok){
  for(const auto& p:kja_console03::pins)if(console03_native::handler(vm,p.slot))++count;else{if(!refused.empty())refused+=',';refused+=p.name;}
 }else refused="VM_not_ready";
 if(!console03_native::code()){if(!refused.empty())refused+=',';refused+="wrapper_preimage_mismatch";}
 console03_result("config v001 enabled="+std::to_string(console03_enabled)+" handlers="+std::to_string(count)+"/"+std::to_string(std::size(kja_console03::pins))+(refused=="VM_not_ready"?" deferred=":" refused=")+(refused.empty()?"none":refused));
}
bool console03_open(devcon_native::Position& p,kja_testkit_native::Vm& v,std::string& reason){
 if(!console03_active()){reason=(console03_native::faulted||consolefix2_native::faulted)?"native fault quarantined this session":"CONSOLE03 disabled or CONSOLE01/02 flag unavailable";return false;}
 if(GetCurrentThreadId()!=game_thread){reason="game-thread safe point required";return false;}
 if(!devcon_native::idle()||!devcon_native::position(p)){reason="loading/dialogue/scripted scene/modal or no stable K2 player; dismiss any pause tutorial with the console closed";return false;}
 if(kja_testkit_native::open(v)!=kja_testkit_native::Open::ok){reason="qualified idle TESTKIT VM unavailable";return false;}
 return true;
}
bool console03_call(const kja_testkit_native::Vm& v,const devcon_native::Position& p,uint32_t target,uintptr_t identity,int slot,console03_native::Shape shape,int arg,int& value){
 return console03_native::invoke(v,p,target,identity,slot,shape,arg,value);
}
bool console03_read(const kja_testkit_native::Vm& v,const devcon_native::Position& p,uint32_t target,uintptr_t identity,int slot,int& value){
 return console03_call(v,p,target,identity,slot,console03_native::Shape::object_read,0,value);
}
struct Console03Vitals {int hp=0,maxhp=0,fp=0,maxfp=0;};
bool console03_vitals(const kja_testkit_native::Vm& v,const devcon_native::Position& p,uint32_t target,uintptr_t identity,Console03Vitals& s,bool hp){
 if(hp&&(!console03_read(v,p,target,identity,49,s.hp)||!console03_read(v,p,target,identity,50,s.maxhp)))return false;
 if(!console03_read(v,p,target,identity,55,s.fp)||!console03_read(v,p,target,identity,56,s.maxfp))return false;
 if(s.fp<0||s.maxfp<0||s.fp>30000||s.maxfp>30000||(hp&&(s.hp<=0||s.hp>30000||s.maxhp<1||s.maxhp>30000))){console03_native::fail("native vitals outside supported living/0..30000 range (no resurrection)");return false;}
 return true;
}
bool console03_refill(const kja_testkit_native::Vm& v,const devcon_native::Position& p,uint32_t target,uintptr_t identity,bool hp,Console03Vitals& before,Console03Vitals& after,bool& changed){
 changed=false;if(!console03_vitals(v,p,target,identity,before,hp))return false;int unused=0;
 if(hp&&before.hp<before.maxhp){if(!console03_call(v,p,target,identity,78,console03_native::Shape::effect,before.maxhp-before.hp,unused))return false;changed=true;}
 if(before.fp<before.maxfp){if(!console03_call(v,p,target,identity,373,console03_native::Shape::effect,before.maxfp-before.fp,unused))return false;changed=true;}
 if(!console03_vitals(v,p,target,identity,after,hp))return false;
 if((hp&&after.hp<after.maxhp)||after.fp<after.maxfp){console03_native::fail("native effect resisted or restoration still pending; readback below maximum");return false;}return true;
}
std::string console03_vitals_text(uint32_t id,const Console03Vitals& v,bool hp){
 return std::to_string(id)+(hp?" hp="+std::to_string(v.hp)+"/"+std::to_string(v.maxhp):std::string())+" fp="+std::to_string(v.fp)+"/"+std::to_string(v.maxfp);
}
bool console03_party(const kja_testkit_native::Vm& v,const devcon_native::Position& p,std::vector<uint32_t>& targets){
 const auto identity=console01_native::identity(p.actor);int count=0;
 if(!console03_call(v,p,p.actor,identity,126,console03_native::Shape::count_read,0,count))return false;
 if(count<0||count>12){console03_native::fail("native active party count outside 0..12");return false;}
 targets={p.actor};for(int n=0;n<count;++n){int value=0;
  if(!console03_call(v,p,p.actor,identity,577,console03_native::Shape::index_object,n,value))return false;
  const auto id=uint32_t(value);if(id==kja_testkit_native::invalid_object||!id){console03_native::fail("native active party index returned no creature");return false;}
  if(std::find(targets.begin(),targets.end(),id)==targets.end())targets.push_back(id);
 }return true;
}
std::string console03_heal(const kja_testkit_native::Vm& v,const devcon_native::Position& p,bool lease){
 std::vector<uint32_t> targets;if(!console03_party(v,p,targets))return "refused: "+std::string(console03_native::failure);
 unsigned healed=0,refused=0;std::string details;
 // Enumeration is complete before the first effect; each target is re-resolved for the transaction.
 for(auto id:targets){const auto identity=console01_native::identity(id);kja_enemy_native::Facts f{};
  if(!kja_enemy_native::facts(id,f,false)||!f.valid||f.area!=p.area||f.hp<=0||(id!=p.actor&&!kja_companion_native::member(id))){++refused;details+=" ["+std::to_string(id)+" refused: not a living current-area party member]";continue;}
  Console03Vitals a{},b{};bool changed=false;
  if(console03_refill(v,p,id,identity,true,a,b,changed)){++healed;details+=" ["+console03_vitals_text(id,b,true)+"]";}
  else{++refused;details+=" ["+std::to_string(id)+" refused: "+console03_native::failure+"]";}
  if(lease&&changed)log("CONSOLE03 lease_tick heal actor=%u hp=%d/%d fp=%d/%d",id,b.hp,b.maxhp,b.fp,b.maxfp);
 }
 return "K2 healed="+std::to_string(healed)+" refused="+std::to_string(refused)+details;
}
void console03_stop_refills(const char* why){
 if(console03_lease.fp.on||console03_lease.heal.on)log("CONSOLE03 lease_release reason=%s actor=%u fp=%d heal=%d",why,console03_lease.scope.actor,int(console03_lease.fp.on),int(console03_lease.heal.on));
 console03_lease.fp.release();console03_lease.heal.release();
}
bool console03_restore_bonus(const devcon_native::Position& now,const kja_testkit_native::Vm& vm,std::string& out){
 if(!console03_lease.bonus){out="no bonus lease";return true;}
 const auto id=console03_lease.scope.actor;const auto identity=console03_lease.identity;
 if(!identity||console01_native::identity(id)!=identity){console03_lease.bonus=false;console03_lease.restore=false;out="original actor incarnation is gone; no new actor was modified";return true;}
 int unused=0,got=0,maxfp=0;
 if(!console03_call(vm,now,id,identity,801,console03_native::Shape::object_set,console03_lease.prior,unused)||!console03_read(vm,now,id,identity,803,got)||!console03_read(vm,now,id,identity,56,maxfp)){out=console03_native::failure;return false;}
 if(got!=console03_lease.prior){out="SetBonusForcePoints prior-value readback mismatch";return false;}
 console03_lease.bonus=false;console03_lease.restore=false;out="bonus="+std::to_string(got)+" max="+std::to_string(maxfp);return true;
}
void console03_report_handlers(){
 if(console03_handlers_reported||!console03_enabled||!devcon_native::idle()||GetCurrentThreadId()!=game_thread)return;
 kja_testkit_native::Vm vm{};if(kja_testkit_native::open(vm)!=kja_testkit_native::Open::ok)return;
 unsigned count=0;std::string refused;
 for(const auto& p:kja_console03::pins)if(console03_native::handler(vm,p.slot))++count;else{if(!refused.empty())refused+=',';refused+=std::to_string(p.slot);}
 console03_handlers_reported=true;
 devcon_print("CONSOLE03 "+std::string(count==std::size(kja_console03::pins)?"ready":"qualification_failed")+" handlers="+std::to_string(count)+"/"+std::to_string(std::size(kja_console03::pins))+" refused="+(refused.empty()?"none":refused));
}
void console03_tick(){
 console03_report_handlers();
 console03_configure();const auto script=kja_script::read();devcon_native::Position p{};const bool world=devcon_native::position(p);
 if(script.loading||script.no_world){
  console03_stop_refills("load/no_world");
  if(console03_lease.bonus){log("CONSOLE03 bonus_release load: original incarnation authority discarded; no writes during load");console03_lease.bonus=false;console03_lease.restore=false;}
  console03_lease.scope={};console03_lease.identity=0;return;
 }
 const bool changed=world&&console03_lease.scope.valid&&(!console01_same(p,console03_lease.scope)||console01_native::identity(p.actor)!=console03_lease.identity);
 if(!console03_active()||changed){console03_stop_refills(changed?"area/leader/incarnation changed":"disabled");if(console03_lease.bonus)console03_lease.restore=true;}
 if(!world||!devcon_native::idle()||GetCurrentThreadId()!=game_thread)return;
 if(console03_lease.restore){kja_testkit_native::Vm vm{};std::string result;
  if(kja_testkit_native::open(vm)==kja_testkit_native::Open::ok&&console03_restore_bonus(p,vm,result))log("CONSOLE03 bonus_restore %s",result.c_str());
  return; // No refill or new scope until the restoration obligation has been handled.
 }
 if(!console03_active()||!console03_lease.scope.valid||!console01_same(p,console03_lease.scope))return;
 const auto now=GetTickCount64();const bool fp=console03_lease.fp.ready(now,true),heal=console03_lease.heal.ready(now,true);
 if(!fp&&!heal)return;kja_testkit_native::Vm vm{};
 if(kja_testkit_native::open(vm)!=kja_testkit_native::Open::ok){console03_stop_refills("VM unavailable");return;}
 if(heal){const auto result=console03_heal(vm,p,true);if(result.find("refused:")!=result.npos||result.find("refused=0")==result.npos){log("CONSOLE03 lease_error heal %s",result.c_str());console03_lease.heal.release();}}
 if(fp&&!heal){Console03Vitals a{},b{};bool did=false;
  if(!console03_refill(vm,p,p.actor,console03_lease.identity,false,a,b,did)){log("CONSOLE03 lease_error fp %s",console03_native::failure);console03_lease.fp.release();}
  else if(did)log("CONSOLE03 lease_tick fp actor=%u before=%d after=%d max=%d",p.actor,a.fp,b.fp,b.maxfp);
 }
}
bool console03_execute(const std::string& text){
 const auto parsed=kja_devcon::parse(text);if(parsed.words.empty())return false;const auto cmd=kja_devcon::lower(parsed.words[0]);if(!kja_console03::owns(cmd))return false;
 const auto& a=parsed.words;auto result=[&](const std::string& s){console03_result(cmd+" "+s);return true;};
 if(!parsed.error.empty())return result("refused: "+parsed.error);
 if(cmd=="takepower")return result("refused: NOT DONE: no native spell-removal handler is qualified; GrantSpell is permanent in memory (this console does not save)");
 int number=0;enum class Action{fp_max,fp_bonus,fp_reset,fp_inf,heal,heal_auto,power,xp,level,credits};Action action{};
 if(cmd=="fp"){
  if(a.size()==2&&kja_devcon::lower(a[1])=="max")action=Action::fp_max;
  else if(a.size()==2&&kja_devcon::lower(a[1])=="reset")action=Action::fp_reset;
  else if(a.size()==3&&kja_devcon::lower(a[1])=="inf"&&kja_devcon::integer(a[2],0,1,number))action=Action::fp_inf;
  else if(a.size()==2&&kja_devcon::integer(a[1],0,5000,number))action=Action::fp_bonus;
  else return result("refused: usage "+std::string(kja_console03::help(cmd)));
 }else if(cmd=="heal"){
  if(a.size()==1)action=Action::heal;
  else if(a.size()==3&&kja_devcon::lower(a[1])=="auto"&&kja_devcon::integer(a[2],0,1,number))action=Action::heal_auto;
  else return result("refused: usage "+std::string(kja_console03::help(cmd)));
 }else if(cmd=="givepower"){if(a.size()!=2)return result("refused: usage givepower <name|id|all>");action=Action::power;}
 else if(cmd=="xp"){if(a.size()!=2||!kja_devcon::integer(a[1],0,50000000,number))return result("refused: xp <0..50000000>");action=Action::xp;}
 else if(cmd=="level"){if(a.size()!=2||!kja_devcon::integer(a[1],1,50,number))return result("refused: level <1..50>");action=Action::level;}
 else if(cmd=="credits"){if(a.size()!=2||!kja_devcon::integer(a[1],0,10000000,number))return result("refused: credits <0..10000000>");action=Action::credits;}
 // Releasing a value-only lease never waits for a mutable game state.
 if(action==Action::fp_inf&&!number){console03_lease.fp.release();return result("inf=0 lease released");}
 if(action==Action::heal_auto&&!number){console03_lease.heal.release();return result("auto=0 lease released");}
 devcon_native::Position p{};kja_testkit_native::Vm vm{};std::string reason;
 if(!console03_open(p,vm,reason))return result("refused: "+reason);
 const auto identity=console01_native::identity(p.actor);if(!identity)return result("refused: no current player incarnation");
 if(console03_lease.restore)return result("refused: previous bonus restoration pending");
 if(console03_lease.scope.valid&&(!console01_same(p,console03_lease.scope)||identity!=console03_lease.identity)&&(console03_lease.bonus||console03_lease.fp.on||console03_lease.heal.on))return result("refused: previous player/area lease is being released");
 auto own_scope=[&](){console03_lease.scope=p;console03_lease.identity=identity;};
 if(action==Action::fp_max){Console03Vitals before{},after{};bool changed=false;
  if(!console03_refill(vm,p,p.actor,identity,false,before,after,changed))return result("refused/partial: "+std::string(console03_native::failure));
  return result("max K2 "+console03_vitals_text(p.actor,after,false)+" feedback=quiet_native_effect");
 }
 if(action==Action::fp_inf||action==Action::heal_auto){
  for(int slot:{55,56,373,220})if(!console03_native::handler(vm,slot))return result("refused: "+std::string(console03_native::failure));
  if(action==Action::heal_auto)for(int slot:{49,50,78,126,577})if(!console03_native::handler(vm,slot))return result("refused: "+std::string(console03_native::failure));
  own_scope();if(action==Action::fp_inf)console03_lease.fp.set(true,GetTickCount64());else console03_lease.heal.set(true,GetTickCount64());
  return result(std::string(action==Action::fp_inf?"inf=1":"auto=1")+" scoped 1 Hz refill actor="+std::to_string(p.actor)+"; release on off/load/area/leader/disable");
 }
 if(action==Action::fp_bonus){int before=0,maxbefore=0,got=0,maxafter=0,unused=0;
  if(!console03_read(vm,p,p.actor,identity,803,before)||!console03_read(vm,p,p.actor,identity,56,maxbefore))return result("refused: "+std::string(console03_native::failure));
  const int prior=console03_lease.bonus?console03_lease.prior:before;
  if(prior<0||prior>5000||number>5000-prior||maxbefore<0||maxbefore>30000||maxbefore-before+prior+number>30000)return result("refused: final bonus must be 0..5000 and maximum FP 0..30000");
  own_scope();console03_lease.prior=prior;console03_lease.bonus=true;console03_lease.applied=prior+number;
  if(!console03_call(vm,p,p.actor,identity,801,console03_native::Shape::object_set,prior+number,unused)||!console03_read(vm,p,p.actor,identity,803,got)||!console03_read(vm,p,p.actor,identity,56,maxafter))return result("refused/partial: "+std::string(console03_native::failure)+"; prior bonus retained for fp reset");
  if(got!=prior+number||maxafter!=maxbefore-before+prior+number)return result("refused/partial: bonus or maximum FP readback mismatch; prior retained for fp reset");
  return result("bonus K2 prior="+std::to_string(prior)+" before="+std::to_string(before)+" bonus="+std::to_string(got)+" max="+std::to_string(maxafter)+"; fp reset restores prior; feedback=quiet_status_summary");
 }
 if(action==Action::fp_reset){std::string restored;if(!console03_restore_bonus(p,vm,restored))return result("reset refused/partial: "+restored);return result("reset "+restored+" feedback=quiet_status_summary");}
 if(action==Action::heal)return result(console03_heal(vm,p,false));
 if(action==Action::power){
  std::vector<const kja_console03::Power*> chosen;const bool all=kja_devcon::lower(a[1])=="all";
  if(all)for(const auto& row:kja_console03::powers)chosen.push_back(&row);
  else{bool ambiguous=false;const auto* row=kja_console03::power(a[1],ambiguous);if(!row)return result(ambiguous?"refused: display name is ambiguous; use a spell id":"refused: not an allowlisted player Force power; creature/internal/unknown rows are never granted");chosen.push_back(row);}
  // Refuse the whole batch before granting if the current loaded table differs from the inspected catalog.
  for(const auto* row:chosen)if(!console03_native::scope(p)||!console03_native::power_row(*row))return result("refused: loaded spells.2da row="+std::to_string(row->id)+" differs from the qualified player-power catalog or C2DA is unavailable; no powers granted");
  std::string granted,known,refused;unsigned ng=0,nk=0,nr=0;
  auto append=[](std::string& list,int id){if(!list.empty())list+=',';list+=std::to_string(id);};
  for(const auto* row:chosen){int acquired=0,unused=0;
   if(!console03_call(vm,p,p.actor,identity,784,console03_native::Shape::spell_read,row->id,acquired)){++nr;append(refused,row->id);reason=console03_native::failure;break;}
   if(acquired){++nk;append(known,row->id);continue;}
   if(!console03_call(vm,p,p.actor,identity,787,console03_native::Shape::spell_grant,row->id,unused)||!console03_call(vm,p,p.actor,identity,784,console03_native::Shape::spell_read,row->id,acquired)){++nr;append(refused,row->id);reason=console03_native::failure;break;}
   if(acquired){++ng;append(granted,row->id);}else{++nr;append(refused,row->id);reason="native GrantSpell did not acquire (class/level/native eligibility)";}
  }
  return result("K2 granted="+std::to_string(ng)+" ["+granted+"] already_known="+std::to_string(nk)+" ["+known+"] refused="+std::to_string(nr)+" ["+refused+"] unattempted="+std::to_string(chosen.size()-ng-nk-nr)+(reason.empty()?std::string():" reason="+reason)+"; feedback=quiet_native_GrantSpell; learned powers persist in memory; no removal qualified");
 }
 int before=0,after=0,unused=0;
 if(action==Action::credits){
  if(!console03_read(vm,p,p.actor,identity,418,before))return result("refused: "+std::string(console03_native::failure));
  if(before<0||before>999999999-number)return result("refused: native balance + request exceeds 999999999");
  if(number&&!console03_call(vm,p,p.actor,identity,322,console03_native::Shape::object_set,number,unused))return result("refused/partial: "+std::string(console03_native::failure));
  if(!console03_read(vm,p,p.actor,identity,418,after))return result("partial: readback failed: "+std::string(console03_native::failure));
  return result("K2 add="+std::to_string(number)+" before="+std::to_string(before)+" after="+std::to_string(after)+(after==before+number?" verified feedback=quiet_status_summary":" native readback mismatch; outcome partial"));
 }
 int actual_level=0;
 if(!console03_read(vm,p,p.actor,identity,166,actual_level))return result("refused: "+std::string(console03_native::failure));
 if(!console03_native::xp_manual_only(p.actor,actual_level))return result("refused: SetXP could replay existing level choices (or level/history state is unqualified); no auto-level allowed");
 if(!console03_read(vm,p,p.actor,identity,395,before))return result("refused: "+std::string(console03_native::failure));
 if(before<0||before>50000000)return result("refused: native XP outside 0..50000000");
 int target=0;
 if(action==Action::level){if(!console03_native::level_xp(number,target))return result("refused: loaded EXPTABLE array unavailable/invalid");if(before>target)return result("K2 requested="+std::to_string(number)+" threshold="+std::to_string(target)+" current_xp="+std::to_string(before)+" already exceeded; native SetXP cannot reduce XP; no auto-level");}
 else{if(number>50000000-before)return result("refused: final XP exceeds 50000000");target=before+number;}
 if(target!=before&&!console03_call(vm,p,p.actor,identity,394,console03_native::Shape::object_set,target,unused))return result("refused/partial: "+std::string(console03_native::failure));
 if(!console03_read(vm,p,p.actor,identity,395,after))return result("partial: XP readback failed: "+std::string(console03_native::failure));
 int level_after=0;if(!console03_read(vm,p,p.actor,identity,166,level_after))return result("partial: XP read back, level readback unavailable: "+std::string(console03_native::failure));
 return result("K2 level_before="+std::to_string(actual_level)+" level_after="+std::to_string(level_after)+(level_after==actual_level?" unchanged ":" UNEXPECTED native level change ")+(action==Action::level?"requested="+std::to_string(number)+" ":std::string())+"before="+std::to_string(before)+" target="+std::to_string(target)+" after="+std::to_string(after)+(after==target?" verified":" native readback mismatch; outcome partial")+"; feedback=quiet_native_XP_update0; open the level-up screen yourself; never auto-level");
}
