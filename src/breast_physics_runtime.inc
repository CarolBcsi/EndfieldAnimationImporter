struct VrHandTouchState {
 bool active=false;
 bool valid[2]{};
 PoseMath::Vector3 pos[2]{};
 PoseMath::Vector3 vel[2]{};
} vrHandTouch;

struct PaizuriTouchState {
 bool active=false;
 void* targetRoot=nullptr;
 int sideMask=3; // bit 0 = right breast (+1), bit 1 = left breast (-1), 3 = both
 float engagement=0.f;
 float impactImpulse=0.f;
 PoseMath::Vector3 relativeVel{};
} paizuriTouch;

struct BreastShift {
 PoseMath::Vector3 base{},written{},delta{};
 bool active=false;
 void Restore(void* bone){
  PoseMath::Vector3 current{};
  if(active&&Living(bone)&&Value(LocalPosition,bone,current)&&PoseMath::SamePosition(current,written))
   WriteValue(SetLocalPosition,bone,base);
  active=false;
 }
 bool ApplyVec(void* bone,PoseMath::Vector3 worldDelta){
  if(BreastPhysics::Length(worldDelta)<=.00001f)return true;
  PoseMath::Vector3 world{};
  if(!Value(LocalPosition,bone,base)||!Value(Position,bone,world))return false;
  world={world.x+worldDelta.x,world.y+worldDelta.y,world.z+worldDelta.z};
  if(!WriteValue(SetPosition,bone,world))return false;
  if(!Value(LocalPosition,bone,written)){WriteValue(SetLocalPosition,bone,base);return false;}
  delta=Handshake::Sub(written,base);
  active=true;
  return true;
 }
 bool Apply(void* bone,float drop){
  return ApplyVec(bone,{0.f,-drop,0.f});
 }
 bool Replay(void* bone){
  if(!active)return true;
  PoseMath::Vector3 current{};
  if(!Value(LocalPosition,bone,current))return false;
  if(PoseMath::SamePosition(current,written))return true;
  base=current;written=Handshake::Add(base,delta);
  return WriteValue(SetLocalPosition,bone,written);
 }
};
struct BreastRuntime {
 bool enabled=false,automatic=true,automaticMain=false,handTouchPartner=false,handTouchControlled=false,reset=true;std::string manual,status="胸部物理未啟用",identity;
 float handPalmPosPct=85.f;
 std::array<float,3> handOffsetCm{0.f,0.f,0.f};
 bool AnyHandTouch()const{return handTouchPartner||handTouchControlled;}
 std::unique_ptr<Pins> pins;void* root=nullptr;void* chest=nullptr;void* right=nullptr;void* left=nullptr;void* rightTip=nullptr;void* leftTip=nullptr;void* entity=nullptr;void* model=nullptr;void* head=nullptr;void* shoulderL=nullptr;void* shoulderR=nullptr;void* handL=nullptr;void* finger1L=nullptr;void* finger2L=nullptr;void* finger4L=nullptr;void* finger21L=nullptr;void* finger22L=nullptr;void* handR=nullptr;void* finger1R=nullptr;void* finger2R=nullptr;void* finger4R=nullptr;void* finger21R=nullptr;void* finger22R=nullptr;PoseMath::Vector3 lever{0,-.04f,.1f};PoseMath::Quaternion chestReference{};bool chestReferenceReady=false,leverReady=false;
 uint64_t lease=0;bool owned=false,wrote=false;PoseMath::Quaternion baseR{},baseL{},writtenR{},writtenL{};
 BreastShift shiftR,shiftL;float actualDropCm=0;
 BreastPhysics::DirectionalResponse spring;BreastPhysics::TouchSpring touchR,touchL;BreastPhysics::PaizuriSpring paizuriR,paizuriL;BreastPhysics::HandCupSpring handCupR,handCupL;float time=0;unsigned loops=0;bool wasPose=false;ULONGLONG scanned=0;
 bool cached=false;ULONGLONG cachedAt=0,loggedAt=0;unsigned long long replays=0;float outputDegrees=0;
} breast;
const Presets::Json& BreastDefaults(){static auto value=Presets::Json::parse(breastDefaultData);return value;}
const Presets::Json& BreastFallbackProfile(){
 static auto value=Presets::Json{{"enabled",true},{"fallback",true},{"frequency",1.8f},{"damping",0.52f},{"limit",30.f},{"gain",0.1667f},{"animation_up",12.f},{"animation_down",15.f}};
 return value;
}
const Presets::Json& BreastProfileFor(const std::string& target){
 const auto& data=BreastDefaults();
 return data.contains(target)?data.at(target):BreastFallbackProfile();
}
void RemoveBreastLayerFor(BreastRuntime& b){b.shiftR.Restore(b.right);b.shiftL.Restore(b.left);if(!b.wrote)return;PoseMath::Quaternion q{};if(Living(b.right)&&Rotation(b.right,q)&&PoseMath::SameRotation(q,b.writtenR))WriteRotation(b.right,b.baseR);if(Living(b.left)&&Rotation(b.left,q)&&PoseMath::SameRotation(q,b.writtenL))WriteRotation(b.left,b.baseL);b.wrote=false;}
void RemoveBreastLayer(){RemoveBreastLayerFor(breast);}
void ClearBreast(){const bool hadRoot=breast.root!=nullptr;RemoveBreastLayer();breast.cached=false;breast.chestReferenceReady=breast.leverReady=false;breast.outputDegrees=0;breast.actualDropCm=0;if(breast.owned&&breast.root&&leases)leases->release(breast.root,id,breast.lease);breast.pins.reset();breast.root=breast.chest=breast.right=breast.left=breast.rightTip=breast.leftTip=breast.entity=breast.model=breast.head=breast.shoulderL=breast.shoulderR=breast.handL=breast.finger1L=breast.finger2L=breast.finger4L=breast.finger21L=breast.finger22L=breast.handR=breast.finger1R=breast.finger2R=breast.finger4R=breast.finger21R=breast.finger22R=nullptr;breast.owned=false;breast.lease=0;breast.spring.Reset();breast.touchR.Reset();breast.touchL.Reset();breast.paizuriR.Reset();breast.paizuriL.Reset();breast.handCupR.Reset();breast.handCupL.Reset();breast.identity.clear();breast.wasPose=false;if(hadRoot)breast.scanned=0;}
void* BreastFind(void* node,const std::string& name,Pins& pins,int& budget,int depth=0){if(name.empty()||!node||depth>48||--budget<0)return nullptr;if(ObjectName(node)==name)return node;int count=0;if(!Value(ChildCount,node,count)||count<0||count>2048)return nullptr;for(int i=0;i<count&&budget>0;++i){void* args[]{&i};auto child=pins.Keep(Call(Child,node,args));if(auto found=BreastFind(child,name,pins,budget,depth+1))return found;}return nullptr;}
bool BindBreast(const std::string& target,bool checkMain=false,bool* outFoundInScene=nullptr){
 if(outFoundInScene)*outFoundInScene=false;
 ClearBreast();if(target.empty()){breast.status="請選擇套用角色";return false;}
 auto pins=std::make_unique<Pins>();int matches=0;void* root=nullptr;void* entity=nullptr;void* model=nullptr;
 auto consider=[&](void* member){if(!member)return;auto m=pins->Keep(Call(Model,member));auto go=m?pins->Keep(Call(ModelGo,m)):nullptr;if(!Living(go)||Presets::Identity(ObjectName(go))!=target)return;root=pins->Keep(Call(GoTransform,go));entity=member;model=go;++matches;};
 if(groupPartnerModel){
  if(Living(groupPartnerModel)&&Presets::Identity(ObjectName(groupPartnerModel))==target){
   root=pins->Keep(Call(GoTransform,groupPartnerModel));entity=nullptr;model=groupPartnerModel;matches=1;
  }
 }else if(checkMain)consider(pins->Keep(Call(Main)));
 else EachPartner(*pins,[&](void* member,void* go,int){if(Presets::Identity(ObjectName(go))!=target)return;root=pins->Keep(Call(GoTransform,go));entity=member;model=go;++matches;});

 if(matches!=1||!Living(root)){breast.status="找不到唯一的指定角色";return false;}
 if(outFoundInScene)*outFoundInScene=true;
 const auto& p=BreastProfileFor(target);
 if(!p.value("enabled",true)){breast.status="原模組未啟用此角色的預設";return false;}
 auto find=[&](const std::string& name){int budget=4096;return BreastFind(root,name,*pins,budget);};
 void* right=find(p.value("right",std::string{})),*left=find(p.value("left",std::string{}));
 if((!right||!left)&&p.value("fallback",true)){
  const char* pairs[][2]={
   {"breast_R_01_jnt","breast_L_01_jnt"},
   {"R_breast_01_jnt","L_breast_01_jnt"},
   {"xiong_R_0_skin_jnt","xiong_L_0_skin_jnt"},
   {"breast_base_R_a_01_jnt","breast_base_L_a_01_jnt"},
   {"breast_R_base_a_01_jnt","breast_L_base_a_01_jnt"},
   {"breast_base_R_a_01_jnt_ctrl","breast_base_L_a_01_jnt_ctrl"},
   {"breast_R_01","breast_L_01"},
   {"R_breast_01","L_breast_01"},
   {"xiong_R_0_skin","xiong_L_0_skin"}
  };
  for(auto& pair:pairs){right=find(pair[0]);left=find(pair[1]);if(right&&left)break;}
 }
 auto chest=right?pins->Keep(Call(Parent,right)):nullptr;
 if(!right||!left||!Living(chest)){
  breast.status=BreastDefaults().contains(target)?"角色缺少胸部骨架，無法套用物理":"此角色沒有胸部骨架";
  return false;
 }
 breast.head=find("Bip001_Head");breast.shoulderL=find("Bip001_L_Clavicle");breast.shoulderR=find("Bip001_R_Clavicle");if(!breast.shoulderL||!breast.shoulderR){breast.shoulderL=find("Bip001_L_UpperArm");breast.shoulderR=find("Bip001_R_UpperArm");}if(!breast.head||!breast.shoulderL||!breast.shoulderR){breast.status="缺少胸腔方向骨架，無法套用物理";breast.head=breast.shoulderL=breast.shoulderR=nullptr;return false;}
 breast.handL=find("Bip001_L_Hand");breast.finger1L=find("Bip001_L_Finger1");breast.finger2L=find("Bip001_L_Finger2");breast.finger4L=find("Bip001_L_Finger4");breast.finger21L=find("Bip001_L_Finger21");breast.finger22L=find("Bip001_L_Finger22");
 breast.handR=find("Bip001_R_Hand");breast.finger1R=find("Bip001_R_Finger1");breast.finger2R=find("Bip001_R_Finger2");breast.finger4R=find("Bip001_R_Finger4");breast.finger21R=find("Bip001_R_Finger21");breast.finger22R=find("Bip001_R_Finger22");
 auto firstChild=[&](void* node)->void*{int count=0;if(!Living(node)||!Value(ChildCount,node,count)||count<=0)return nullptr;int i=0;void* args[]{&i};return pins->Keep(Call(Child,node,args));};
 breast.rightTip=firstChild(right);breast.leftTip=firstChild(left);
 breast.root=root;breast.entity=entity;breast.model=model;breast.right=right;breast.left=left;breast.chest=chest;breast.identity=target;breast.pins=std::move(pins);Log("Breast bones bound: "+target+" right="+ObjectName(right)+" left="+ObjectName(left)+" driver="+ObjectName(chest));return true;
}
struct BreastPoseContext {bool borrowed=false,animated=false,paused=false,stopped=false;bool main=false;uint64_t lease=0;float time=0;unsigned loops=0;};
BreastPoseContext BreastContextFor(const Pose& p,const BreastRuntime& b){BreastPoseContext c;if(!p.pins)return c;c.main=p.root==b.root;c.borrowed=c.main||p.reverse.root==b.root;if(!c.borrowed)return c;c.lease=c.main?p.lease:p.reverse.lease;c.stopped=c.main?p.mainStopped:p.partnerStopped;bool controlled=c.main&&bool(p.controlledClip);c.animated=p.mode==Mode::Custom&&!c.stopped&&(controlled||p.clip&&(c.main?p.clip->targetActor==0:p.clip->targetActor==1));c.paused=c.animated&&(controlled?p.mainPaused:p.clipPaused);c.time=controlled?p.mainTime:p.clipTime;c.loops=c.main?0:p.loopCount;return c;}
BreastPoseContext BreastContext(){return BreastContextFor(pose,breast);}
std::string BreastActivePartner(){
 if(pose.pins&&Living(pose.targetModel)){
  auto activeId=Presets::Identity(ObjectName(pose.targetModel));
  if(!activeId.empty())return activeId;
 }
 if(!workflow.draft.target.empty())return workflow.draft.target;
 if(!selectedIdentity.empty())return selectedIdentity;
 if(spawnedCharacter.object&&Living(spawnedCharacter.object)&&!spawnedCharacter.identity.empty())return spawnedCharacter.identity;
 return {};
}
std::string BreastTarget(bool* outCheckMain=nullptr){
 if(outCheckMain)*outCheckMain=false;
 if(breast.automaticMain){
  Pins pins;auto main=pins.Keep(Call(Main));auto model=main?pins.Keep(Call(Model,main)):nullptr;auto go=model?pins.Keep(Call(ModelGo,model)):nullptr;
  auto mainId=Living(go)?Presets::Identity(ObjectName(go)):std::string{};
  // When controlling Male Endministrator during an active partner interaction, fall back to the female partner.
  if(mainId=="chr_0002_endminm"&&pose.pins&&Living(pose.targetModel)){
   auto partnerId=BreastActivePartner();
   if(!partnerId.empty())return partnerId;
  }
  if(outCheckMain)*outCheckMain=true;
  return mainId;
 }
 if(breast.automatic||breast.manual.empty())return BreastActivePartner();
 return breast.manual;
}
#include "breast_physics_hooks.inc"
std::string BreastDiagnostics(){return "動畫回呼："+std::to_string(breastHooks.calls[0])+" / "+std::to_string(breastHooks.calls[1])+" / "+std::to_string(breastHooks.calls[2])+" · 配角回呼："+std::to_string(breastHooks.matched)+" · 重播："+std::to_string(breast.replays)+" · 角度："+std::to_string(breast.outputDegrees)+" · ΔY (cm): "+std::to_string(-breast.actualDropCm);}
Presets::Json BreastJson(){auto characters=Presets::Json::array();for(auto& [key,p]:BreastDefaults().items())if(p.value("enabled",true))characters.push_back({{"id",key},{"name",p.value("name",key)}});const auto att=AttachmentSettings(workflow.draft);return {{"enabled",breast.enabled},{"automatic",breast.automatic},{"automatic_main",breast.automaticMain},{"hand_touch",att.handTouchPartner||att.handTouchControlled},{"hand_touch_partner",att.handTouchPartner},{"hand_touch_controlled",att.handTouchControlled},{"hand_palm_pos",att.handPalmPosPct},{"hand_offset_cm",att.handOffsetCm},{"manual",breast.manual},{"status",breast.status},{"diagnostic",BreastDiagnostics()},{"output_degrees",breast.outputDegrees},{"hooks_ready",breastHooks.ready},{"replays",breast.replays},{"characters",characters}};}
bool ReadPalmSample(void* hand,void* finger1,void* finger2,void* finger4,void* finger21,void* finger22,float palmPosPct,PoseMath::Vector3& outPos,float& outGrip,PoseMath::Vector3& outDir){
 outGrip=0.f;outDir={};
 PoseMath::Vector3 hPos{};
 if(!Living(hand)||!Value(Position,hand,hPos)||!PoseMath::Finite(hPos))return false;
 PoseMath::Vector3 f1{},f2{},f4{},f21{},f22{};
 const bool hasF2=Living(finger2)&&Value(Position,finger2,f2)&&PoseMath::Finite(f2);
 const bool hasF1=Living(finger1)&&Value(Position,finger1,f1)&&PoseMath::Finite(f1);
 const bool hasF4=Living(finger4)&&Value(Position,finger4,f4)&&PoseMath::Finite(f4);
 const bool hasF21=Living(finger21)&&Value(Position,finger21,f21)&&PoseMath::Finite(f21);
 const bool hasF22=Living(finger22)&&Value(Position,finger22,f22)&&PoseMath::Finite(f22);
 if(hasF2){
  PoseMath::Vector3 knuckle=f2;
  if(hasF1&&hasF4){
   knuckle={f1.x*0.30f+f2.x*0.40f+f4.x*0.30f,f1.y*0.30f+f2.y*0.40f+f4.y*0.30f,f1.z*0.30f+f2.z*0.40f+f4.z*0.30f};
  }
  PoseMath::Vector3 palmAxis{knuckle.x-hPos.x,knuckle.y-hPos.y,knuckle.z-hPos.z};
  if(BreastPhysics::Unit(palmAxis)){
   outDir=palmAxis;
   PoseMath::Vector3 fingerSeg{};
   bool hasSeg=false;
   if(hasF21&&hasF22){fingerSeg={f22.x-f21.x,f22.y-f21.y,f22.z-f21.z};hasSeg=BreastPhysics::Unit(fingerSeg);}
   else if(hasF21){fingerSeg={f21.x-f2.x,f21.y-f2.y,f21.z-f2.z};hasSeg=BreastPhysics::Unit(fingerSeg);}
   if(hasSeg){
    const float dot=palmAxis.x*fingerSeg.x+palmAxis.y*fingerSeg.y+palmAxis.z*fingerSeg.z;
    outGrip=std::clamp((0.85f-dot)/1.00f,0.f,1.f);
   }
  }
  // User-tunable contact point along wrist -> knuckles (0..100%) -> mid-fingers (100..150%).
  const float t=std::clamp(palmPosPct,0.f,150.f)*0.01f;
  PoseMath::Vector3 palm{};
  if(t<=1.f){
   palm=PoseMath::Lerp(hPos,knuckle,t);
  }else if(hasF21){
   palm=PoseMath::Lerp(knuckle,f21,(t-1.f)*2.f);
  }else{
   palm={hPos.x+(knuckle.x-hPos.x)*t,hPos.y+(knuckle.y-hPos.y)*t,hPos.z+(knuckle.z-hPos.z)*t};
  }
  outPos=palm;
  return PoseMath::Finite(outPos);
 }
 outPos=hPos;
 return true;
}
PoseMath::Vector3 ReadBreastCupCenter(void* tipBone,const PoseMath::Vector3& basePos,const PoseMath::Quaternion& frame){
 PoseMath::Vector3 tipPos{};
 if(Living(tipBone)&&Value(Position,tipBone,tipPos)&&PoseMath::Finite(tipPos)){
  const float len=BreastPhysics::Length({tipPos.x-basePos.x,tipPos.y-basePos.y,tipPos.z-basePos.z});
  if(len>=0.025f&&len<=0.16f)return PoseMath::Lerp(basePos,tipPos,0.75f);
 }
 const auto fwd=PoseMath::Rotate(frame,{0.f,0.f,0.075f});
 return {basePos.x+fwd.x,basePos.y+fwd.y,basePos.z+fwd.z};
}
void PumpBreast(float dt){
 const bool vrTouchActive=vrHandTouch.active&&(vrHandTouch.valid[0]||vrHandTouch.valid[1]);
 const bool paizuriActive=paizuriTouch.active;
 const bool handTouchActive=breast.AnyHandTouch();
 if(!breast.enabled&&!vrTouchActive&&!paizuriActive&&!handTouchActive){ClearBreast();breast.status="胸部物理未啟用";return;}
 if(!breastHooks.ready){ClearBreast();breast.status=breastHooks.error.empty()?"胸部物理動畫入口尚未就緒":breastHooks.error;return;}
 bool checkMain=false;
 auto target=groupPartnerModel?(Living(groupPartnerModel)?Presets::Identity(ObjectName(groupPartnerModel)):std::string{}):BreastTarget(&checkMain);
 const auto partnerFallback=(!groupPartnerModel&&!checkMain&&!breast.automatic&&!breast.manual.empty())?BreastActivePartner():std::string{};
 if(breast.reset){ClearBreast();breast.scanned=0;breast.reset=false;}
 if(target.empty()){ClearBreast();breast.status="請選擇套用角色";return;}
 if(breast.root){
  bool found=false;
  if(groupPartnerModel){
   found=Living(groupPartnerModel)&&breast.model==groupPartnerModel;
  }else if(breast.entity==nullptr){
   found=!checkMain&&breast.model==GeneratedPartner(breast.identity);
  }else if(checkMain){
   auto main=Call(Main);auto model=main==breast.entity?Call(Model,main):nullptr;
   found=model&&Call(ModelGo,model)==breast.model;
  }else{
   Pins pins;
   EachPartner(pins,[&](void* member,void* go,int){if(member==breast.entity&&go==breast.model)found=true;});
  }
  const bool isFallback=!checkMain&&!partnerFallback.empty()&&breast.identity==partnerFallback&&breast.identity!=target;
  const bool matchesWanted=(breast.identity==target)||isFallback;
  if(!found||!Living(breast.root)||!matchesWanted)ClearBreast();
  else if(isFallback){
   // Re-check every 1s in case the manually chosen character enters the scene later.
   if(GetTickCount64()-breast.scanned>=1000){
    breast.scanned=GetTickCount64();
    Pins probe;int primaryMatches=0;
    EachPartner(probe,[&](void*,void* go,int){if(Presets::Identity(ObjectName(go))==target)++primaryMatches;});
    if(primaryMatches==1&&BreastProfileFor(target).value("enabled",true))ClearBreast();
   }
  }
 }

 if(!breast.root){
  if(GetTickCount64()-breast.scanned<500)return;
  breast.scanned=GetTickCount64();
  bool foundInScene=false;
  if(!BindBreast(target,checkMain,&foundInScene)){
   if(!foundInScene&&!partnerFallback.empty()&&partnerFallback!=target&&BindBreast(partnerFallback,false)){
    target=partnerFallback;
   }else{
    return;
   }
  }
 }
 const std::string activeTarget=breast.identity.empty()?target:breast.identity;
 auto context=BreastContext();
 if(breast.owned&&context.borrowed){ClearBreast();return;}
 if(!context.borrowed&&!breast.owned){breast.lease=leases->acquire(breast.root,id);breast.owned=breast.lease!=0;}
 if(!(context.borrowed?leases->owns(breast.root,id,context.lease):breast.owned&&leases->owns(breast.root,id,breast.lease))){breast.status="角色骨架控制權暫不可用";return;}
 bool discontinuity=context.animated!=breast.wasPose||(context.animated&&(context.loops!=breast.loops||context.time<breast.time||std::abs(context.time-breast.time)>std::max(.12f,dt*2)));breast.wasPose=context.animated;breast.time=context.time;breast.loops=context.loops;if(discontinuity){breast.spring.Reset();breast.handCupR.Reset();breast.handCupL.Reset();}
 PoseMath::Vector3 p{},head{},left{},right{},positionR{},positionL{};PoseMath::Quaternion frame{},chestWorld{},worldR{},worldL{};
 if(!Value(Position,breast.chest,p)||!Value(WorldRotation,breast.chest,chestWorld)||!PoseMath::Normalize(chestWorld)||!Rotation(breast.right,breast.baseR)||!Rotation(breast.left,breast.baseL)||!Value(WorldRotation,breast.right,worldR)||!Value(WorldRotation,breast.left,worldL)){ClearBreast();breast.status="胸腔方向或骨架讀取失敗";return;}
 if(!breast.chestReferenceReady){if(!Value(Position,breast.head,head)||!Value(Position,breast.shoulderL,left)||!Value(Position,breast.shoulderR,right)||!BreastPhysics::ChestFrame(p,head,left,right,frame)){ClearBreast();breast.status="胸腔方向或骨架讀取失敗";return;}breast.chestReference=PoseMath::Multiply(PoseMath::Inverse(chestWorld),frame);breast.chestReferenceReady=true;}
 frame=PoseMath::Multiply(chestWorld,breast.chestReference);

 if(!breast.leverReady&&Value(Position,breast.right,positionR)&&Value(Position,breast.left,positionL)){auto arm=PoseMath::Rotate(PoseMath::Inverse(frame),{(positionR.x+positionL.x)*.5f-p.x,(positionR.y+positionL.y)*.5f-p.y,(positionR.z+positionL.z)*.5f-p.z});breast.lever={0,std::clamp(arm.y,-.15f,.15f),std::clamp(arm.z,.04f,.2f)};if(std::abs(breast.lever.y)<.01f)breast.lever.y=-.04f;breast.leverReady=true;}
 const auto& profile=BreastProfileFor(activeTarget);float limit=std::max(profile.value("animation_up",0.f),profile.value("animation_down",0.f))*.01745329252f*2.f;
 auto baseAngles=breast.enabled?breast.spring.Step(p,frame,breast.lever,dt,profile.value("frequency",2.f),profile.value("damping",.52f),limit,context.paused,context.animated?.55f:0.f):PoseMath::Vector3{};
 PoseMath::Vector3 touchAngR{},touchAngL{},touchShiftR{},touchShiftL{};
 if(vrTouchActive&&Value(Position,breast.right,positionR)&&Value(Position,breast.left,positionL)){
  const float touchLimit=std::max(limit,0.55f);
  breast.touchR.Step(positionR,frame,breast.lever,vrHandTouch.pos,vrHandTouch.vel,vrHandTouch.valid,dt,touchLimit,touchAngR,touchShiftR);
  breast.touchL.Step(positionL,frame,breast.lever,vrHandTouch.pos,vrHandTouch.vel,vrHandTouch.valid,dt,touchLimit,touchAngL,touchShiftL);
 } else {
  breast.touchR.Reset();breast.touchL.Reset();
 }
 PoseMath::Vector3 paizuriAngR{},paizuriAngL{},paizuriShiftR{},paizuriShiftL{};
 const bool paizuriMatches=paizuriTouch.active&&(!paizuriTouch.targetRoot||paizuriTouch.targetRoot==breast.root);
 const bool paizuriSettling=BreastPhysics::Length(breast.paizuriR.angle)>1e-4f||BreastPhysics::Length(breast.paizuriR.shift)>1e-5f||
                            BreastPhysics::Length(breast.paizuriL.angle)>1e-4f||BreastPhysics::Length(breast.paizuriL.shift)>1e-5f;
 if(paizuriMatches||paizuriSettling){
  const float pLimit=std::max(limit,0.55f);
  const float pImpact=paizuriMatches?paizuriTouch.impactImpulse:0.f;
  const bool pRight=paizuriMatches&&((paizuriTouch.sideMask&1)!=0);
  const bool pLeft=paizuriMatches&&((paizuriTouch.sideMask&2)!=0);
  breast.paizuriR.Step(+1.f,pRight,pRight?paizuriTouch.engagement:0.f,frame,breast.lever,paizuriTouch.relativeVel,dt,pLimit,paizuriAngR,paizuriShiftR,pRight?pImpact:0.f);
  breast.paizuriL.Step(-1.f,pLeft,pLeft?paizuriTouch.engagement:0.f,frame,breast.lever,paizuriTouch.relativeVel,dt,pLimit,paizuriAngL,paizuriShiftL,pLeft?pImpact:0.f);
 }
 PoseMath::Vector3 handCupAngR{},handCupAngL{},handCupShiftR{},handCupShiftL{};
 const bool handCupSettling=BreastPhysics::Length(breast.handCupR.angle)>1e-4f||BreastPhysics::Length(breast.handCupR.shift)>1e-5f||
                            BreastPhysics::Length(breast.handCupL.angle)>1e-4f||BreastPhysics::Length(breast.handCupL.shift)>1e-5f;
 if((handTouchActive||handCupSettling)&&Value(Position,breast.right,positionR)&&Value(Position,breast.left,positionL)){
  PoseMath::Vector3 palms[4]{};
  PoseMath::Vector3 palmDirs[4]{};
  float palmGrips[4]{};
  bool palmValid[4]{};
  if(breast.handTouchPartner){
   palmValid[0]=ReadPalmSample(breast.handL,breast.finger1L,breast.finger2L,breast.finger4L,breast.finger21L,breast.finger22L,breast.handPalmPosPct,palms[0],palmGrips[0],palmDirs[0]);
   palmValid[1]=ReadPalmSample(breast.handR,breast.finger1R,breast.finger2R,breast.finger4R,breast.finger21R,breast.finger22R,breast.handPalmPosPct,palms[1],palmGrips[1],palmDirs[1]);
  }
  if(breast.handTouchControlled&&pose.pins&&pose.reverse.root==breast.root){
   void *mHL=nullptr,*mF1L=nullptr,*mF2L=nullptr,*mF4L=nullptr,*mF21L=nullptr,*mF22L=nullptr;
   void *mHR=nullptr,*mF1R=nullptr,*mF2R=nullptr,*mF4R=nullptr,*mF21R=nullptr,*mF22R=nullptr;
   for(const auto& fb:pose.fullBones){
    if(fb.info.actor!=0)continue;
    if(fb.info.name=="Bip001_L_Hand")mHL=fb.bone;
    else if(fb.info.name=="Bip001_L_Finger1")mF1L=fb.bone;
    else if(fb.info.name=="Bip001_L_Finger2")mF2L=fb.bone;
    else if(fb.info.name=="Bip001_L_Finger4")mF4L=fb.bone;
    else if(fb.info.name=="Bip001_L_Finger21")mF21L=fb.bone;
    else if(fb.info.name=="Bip001_L_Finger22")mF22L=fb.bone;
    else if(fb.info.name=="Bip001_R_Hand")mHR=fb.bone;
    else if(fb.info.name=="Bip001_R_Finger1")mF1R=fb.bone;
    else if(fb.info.name=="Bip001_R_Finger2")mF2R=fb.bone;
    else if(fb.info.name=="Bip001_R_Finger4")mF4R=fb.bone;
    else if(fb.info.name=="Bip001_R_Finger21")mF21R=fb.bone;
    else if(fb.info.name=="Bip001_R_Finger22")mF22R=fb.bone;
   }
   palmValid[2]=ReadPalmSample(mHL,mF1L,mF2L,mF4L,mF21L,mF22L,breast.handPalmPosPct,palms[2],palmGrips[2],palmDirs[2]);
   palmValid[3]=ReadPalmSample(mHR,mF1R,mF2R,mF4R,mF21R,mF22R,breast.handPalmPosPct,palms[3],palmGrips[3],palmDirs[3]);
  }
  const PoseMath::Vector3 cupR=ReadBreastCupCenter(breast.rightTip,positionR,frame);
  const PoseMath::Vector3 cupL=ReadBreastCupCenter(breast.leftTip,positionL,frame);
  const PoseMath::Vector3 userOffMeters{breast.handOffsetCm[0]*0.01f,breast.handOffsetCm[1]*0.01f,breast.handOffsetCm[2]*0.01f};
  const float hcLimit=std::max(limit,0.65f);
  breast.handCupR.Step(+1.f,handTouchActive,positionR,positionL,p,frame,breast.lever,palms,palmValid,4,dt,hcLimit,context.paused,handCupAngR,handCupShiftR,&cupR,&cupL,palmGrips,palmDirs,userOffMeters);
  breast.handCupL.Step(-1.f,handTouchActive,positionL,positionR,p,frame,breast.lever,palms,palmValid,4,dt,hcLimit,context.paused,handCupAngL,handCupShiftL,&cupL,&cupR,palmGrips,palmDirs,userOffMeters);
 }
 const PoseMath::Vector3 anglesR{baseAngles.x+touchAngR.x+paizuriAngR.x+handCupAngR.x,baseAngles.y+touchAngR.y+paizuriAngR.y+handCupAngR.y,baseAngles.z+touchAngR.z+paizuriAngR.z+handCupAngR.z};
 const PoseMath::Vector3 anglesL{baseAngles.x+touchAngL.x+paizuriAngL.x+handCupAngL.x,baseAngles.y+touchAngL.y+paizuriAngL.y+handCupAngL.y,baseAngles.z+touchAngL.z+paizuriAngL.z+handCupAngL.z};
 breast.writtenR=BreastPhysics::BoneOutput(breast.baseR,worldR,frame,anglesR);breast.writtenL=BreastPhysics::BoneOutput(breast.baseL,worldL,frame,anglesL);float angle=std::max(BreastPhysics::Length(anglesR),BreastPhysics::Length(anglesL));
 bool wroteRight=WriteRotation(breast.right,breast.writtenR);breast.wrote=wroteRight;if(!wroteRight||!WriteRotation(breast.left,breast.writtenL)){RemoveBreastLayer();ClearBreast();breast.status="胸部物理寫入失敗";return;}
 // A side-lying chest needs a translation at the pivot as well as rotation; VR hand touch, paizuri & hand cupping also squish/shift locally.
 const float up=PoseMath::Rotate(frame,{0,1,0}).y;
 const float drop=breast.enabled?(.03f*std::clamp((.98f-up)/.98f,0.f,1.f)):0.f;
 const PoseMath::Vector3 shiftVecR{touchShiftR.x+paizuriShiftR.x+handCupShiftR.x,touchShiftR.y+paizuriShiftR.y+handCupShiftR.y-drop,touchShiftR.z+paizuriShiftR.z+handCupShiftR.z};
 const PoseMath::Vector3 shiftVecL{touchShiftL.x+paizuriShiftL.x+handCupShiftL.x,touchShiftL.y+paizuriShiftL.y+handCupShiftL.y-drop,touchShiftL.z+paizuriShiftL.z+handCupShiftL.z};
 breast.actualDropCm=0;
 if(BreastPhysics::Length(shiftVecR)>.00001f||BreastPhysics::Length(shiftVecL)>.00001f){
  PoseMath::Vector3 before{},after{};
  if(!Value(Position,breast.right,before)||!breast.shiftR.ApplyVec(breast.right,shiftVecR)||
     !breast.shiftL.ApplyVec(breast.left,shiftVecL)||!Value(Position,breast.right,after)){
   ClearBreast();breast.status="胸部位移寫入失敗";return;
  }
  breast.actualDropCm=(before.y-after.y)*100.f;
 }
 breast.wrote=true;breast.cached=true;breast.cachedAt=GetTickCount64();breast.outputDegrees=angle*57.29577951f;breast.status="胸部物理已套用："+CharacterNames::Name(activeTarget);if(GetTickCount64()-breast.loggedAt>2000){breast.loggedAt=GetTickCount64();Log("Breast physics: "+activeTarget+" "+BreastDiagnostics());}
}
