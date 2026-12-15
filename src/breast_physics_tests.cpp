#include "breast_physics.h"
#include "breast_defaults.h"
#include <nlohmann/json.hpp>
#include <iostream>
#include <limits>
int main(){int errors=0;auto check=[&](bool v,const char* name){if(!v){++errors;std::cerr<<name<<'\n';}};
 BreastPhysics::Spring s;float result=0;
 for(int i=0;i<120;++i)result=s.Step({}, {},1.f/60,2,.52f,.5f,.2f);
 check(result==0,"stationary chest must not invent oscillation");
 result=s.Step({0,.01f,0},{},1.f/60,2,.52f,.5f,.2f);
 check(std::abs(result)>0,"chest movement drives the spring");
 for(int i=0;i<600;++i){float dt=i%2?1.f/30:1.f/144;result=s.Step({0,.01f+std::sin(float(i))*.02f,0},{},dt,2,.52f,.5f,.2f);check(std::isfinite(result)&&std::abs(result)<=.5f,"variable frame rate stays finite and bounded");}
 for(int i=0;i<360;++i)result=s.Step({0,.01f,0},{},1.f/60,2,.52f,.5f,.2f,true);
 check(std::abs(result)<.0001f,"pause settles without new driving force");
 s.Step({0,.02f,0},{},1.f/60,2,.52f,.5f,.2f);
 check(s.Step({10,0,0},{},1.f/60,2,.52f,.5f,.2f)==0,"teleport resets instead of causing an impulse");
 s.Step({}, {},1.f/60,2,.52f,.5f,.2f);check(s.Step({},PoseMath::YawPitch(180,0),1.f/60,2,.52f,.5f,.2f)==0,"large rotation discontinuity resets");
 check(s.Step({}, {},1,2,.52f,.5f,.2f)==0&&!s.ready,"long stalled frame resets");
 check(s.Step({std::numeric_limits<float>::quiet_NaN(),0,0},{},.016f,2,.52f,.5f,.2f)==0&&!s.ready,"invalid input cannot propagate NaN");
 s.Reset();check(!s.ready&&s.angle==0&&s.velocity==0,"explicit seek or switch reset clears history");
 BreastPhysics::AnimationResponse animation;float maximum=0;
 for(int i=0;i<240;++i){float time=i/60.f;auto position=PoseMath::Vector3{0,.02f*std::sin(time*6.2831853f),0};float a=animation.Step(position,{},1.f/60,10,20,2.1f,1,.7f,false);maximum=std::max(maximum,std::abs(a));check(std::abs(a)<=20*.01745329252f,"imported animation respects calibrated maximum");}
 check(maximum>3*.01745329252f,"small animated chest movement produces a visible calibrated response");
 for(int i=0;i<420;++i)result=animation.Step({}, {},1.f/60,10,20,2.1f,1,.7f,true);
 check(std::abs(result)<.0001f,"paused animation response settles to zero");
 animation.Reset();maximum=0;for(int i=0;i<180;++i){float a=animation.Step({},PoseMath::YawPitch(i/60.f*30,0),1.f/60,10,20,2.1f,.5f,.7f,false);maximum=std::max(maximum,std::abs(a));}
 check(maximum>3*.01745329252f,"rotation without translation also drives imported-animation physics");
 animation.Reset();for(int i=0;i<180;++i)result=animation.Step({}, {},1.f/60,10,20,2.1f,.5f,.7f,false);
 check(result==0,"playing a static pose does not manufacture continuous shaking");
 auto profiles=nlohmann::json::parse(breastDefaultData);
 for(const auto& [id,right,left]:std::array{
  std::array{"chr_0017_yvonne","breast_R_01_jnt","breast_L_01_jnt"},
  std::array{"chr_0027_tangtang","xiong_R_0_skin_jnt","xiong_L_0_skin_jnt"},
  std::array{"chr_0036_jsspsi","R_breast_01_jnt","L_breast_01_jnt"},
  std::array{"chr_0039_mimino","breast_R_base_a_01_jnt","breast_L_base_a_01_jnt"},
  std::array{"chr_0040_sweetpie","R_breast_01_jnt","L_breast_01_jnt"}
 }){
  check(profiles.contains(id)&&profiles[id]["enabled"]==true&&
        profiles[id]["right"]==right&&profiles[id]["left"]==left,
        "new operator uses the two verified skin bones");
 }
 check(profiles.size()==24,"all 20 upstream and 4 additional character profiles are represented");
 BreastPhysics::DirectionalResponse directional;PoseMath::Vector3 angles{};float peak=0;
 for(int i=0;i<240;++i){angles=directional.Step({0,.04f*std::sin(i/60.f*6.2831853f),0},{},{0,0,.1f},1.f/60,1.8f,.52f,.35f,false);peak=std::max(peak,BreastPhysics::Length(angles));check(std::abs(angles.y)<.00001f&&std::abs(angles.z)<.00001f,"vertical acceleration drives pitch, never sideways yaw");}
 check(peak>.01f,"directional inertia responds to chest acceleration");
 auto chestFrame=PoseMath::YawPitch(90,0);auto boneWorld=PoseMath::Multiply(chestFrame,BreastPhysics::RotationVector({0,0,1.5707963f}));
 auto forwardInBone=PoseMath::Rotate(PoseMath::Inverse(boneWorld),PoseMath::Rotate(chestFrame,{0,0,1}));
 auto output=BreastPhysics::BoneOutput(boneWorld,boneWorld,chestFrame,{.1f,0,0});auto tip=PoseMath::Rotate(PoseMath::Inverse(chestFrame),PoseMath::Rotate(output,forwardInBone));
 check(std::abs(tip.x)<.00001f&&std::abs(tip.y)>.05f,"bone orientation conjugation preserves anatomical vertical response for a rotated bone and character");
 PoseMath::Quaternion reconstructed{};check(BreastPhysics::ChestFrame({},PoseMath::Rotate(chestFrame,{0,1,0}),PoseMath::Rotate(chestFrame,{-1,0,0}),PoseMath::Rotate(chestFrame,{1,0,0}),reconstructed),"chest frame reconstructs from anatomical joints");
 auto facing=PoseMath::Rotate(reconstructed,{0,0,1});check(std::abs(facing.x-1)<.0001f&&std::abs(facing.y)<.0001f,"chest frame matches anatomical forward direction");
 for(int i=0;i<420;++i)angles=directional.Step({}, {},{0,0,.1f},1.f/60,1.8f,.52f,.35f,true);
 check(BreastPhysics::Length(angles)<.0001f,"paused directional response settles");directional.Reset();
 for(int i=0;i<180;++i)angles=directional.Step({}, {},{0,0,.1f},1.f/60,1.8f,.52f,.35f,false);
 check(BreastPhysics::Length(angles)==0,"stationary directional physics does not invent periodic motion");
 BreastPhysics::MotionSamples trajectory;float peakAcceleration=0;double time=0;
 for(int i=0;i<360;++i){float dt=i%3==0?1.f/30:1.f/120;time+=dt;auto a=trajectory.Add({0,float(time*.2),0},dt);peakAcceleration=std::max(peakAcceleration,BreastPhysics::Length(a));}
 check(peakAcceleration<.01f,"constant velocity with uneven frame timing does not manufacture acceleration bursts");
 trajectory.Reset();peakAcceleration=0;time=0;for(int i=0;i<900;++i){float dt=i%2?1.f/45:1.f/90;time+=dt;auto a=trajectory.Add({0,.02f*float(std::sin(time*6.2831853)),0},dt);if(i>20)peakAcceleration=std::max(peakAcceleration,BreastPhysics::Length(a));}
 check(peakAcceleration>.5f&&peakAcceleration<1.5f,"stable periodic bobbing remains periodic and bounded under frame jitter");
 trajectory.Reset();for(int i=0;i<12;++i)trajectory.Add({},1.f/60);auto spike=trajectory.Add({0,.1f,0},1.f/60);check(BreastPhysics::Length(spike)==0,"an isolated position glitch resets the trajectory instead of injecting a violent impulse");
 BreastPhysics::DirectionalResponse inertiaOnly,withLag;float originalPeak=0,lagPeak=0;double directionCorrelation=0;auto tilted=PoseMath::YawPitch(0,23);
 for(int i=0;i<900;++i){float t=i/60.f;PoseMath::Vector3 p{0,.02f*std::sin(t*6.2831853f),0};auto original=inertiaOnly.Step(p,tilted,{0,0,.1f},1.f/60,1.8f,.52f,.35f,false);auto response=withLag.Step(p,tilted,{0,0,.1f},1.f/60,1.8f,.52f,.35f,false,.55f);if(i>180){originalPeak=std::max(originalPeak,BreastPhysics::Length(original));lagPeak=std::max(lagPeak,BreastPhysics::Length(response));auto delta=BreastPhysics::RotationVector(response);auto tip=PoseMath::Rotate(tilted,PoseMath::Rotate(delta,{0,0,.1f}));auto rest=PoseMath::Rotate(tilted,{0,0,.1f});directionCorrelation+=(tip.y-rest.y)*(.02f*6.2831853f*std::cos(t*6.2831853f));}check(BreastPhysics::Length(response)<=.35f,"velocity lag respects the character amplitude limit");}
 check(lagPeak>originalPeak*2,"continuous bobbing gets a stronger relative response with velocity lag");check(directionCorrelation<0,"23-degree tilted chest moves opposite vertical body velocity on average");
 for(int i=0;i<420;++i)angles=withLag.Step({},tilted,{0,0,.1f},1.f/60,1.8f,.52f,.35f,true,.55f);
 BreastPhysics::DirectionalResponse stationary;
 auto restTilt=stationary.Step({},tilted,{0,0,.1f},1.f/60,1.8f,.52f,.35f,true);
 check(std::abs(angles.x-restTilt.x)<.0001f,"paused tilt settles at gravitational equilibrium");
 for(float side:{-1.f,1.f}){
  directional.Reset();
  auto roll=BreastPhysics::RotationVector({0,0,side*1.5707963f});
  for(int i=0;i<180;++i)angles=directional.Step({},roll,{0,0,.1f},1.f/60,2,.52f,.35f,i>90);
  auto displaced=PoseMath::Rotate(roll,PoseMath::Rotate(BreastPhysics::RotationVector(angles),{0,0,.1f}));
  check(displaced.y<-.01f,"both sideways poses sag toward world down even while paused");
  for(int i=0;i<240;++i)angles=directional.Step({}, {},{0,0,.1f},1.f/60,2,.52f,.35f,true);
  check(BreastPhysics::Length(angles)<.0001f,"returning upright restores the standing shape");
 }
 for(auto& [key,p]:profiles.items()){check(key.starts_with("chr_")&&p["frequency"].get<float>()>0&&p["damping"].get<float>()>0&&p["limit"].get<float>()>=0,"character calibration is valid");check(p["axis"]=="X"||p["axis"]=="Y"||p["axis"]=="Z","valid per-character bone axis");}
 {
  BreastPhysics::TouchSpring ts;
  PoseMath::Vector3 handPos[2]{{0.f,-0.04f,0.06f},{2.f,2.f,2.f}};
  PoseMath::Vector3 handVel[2]{{0.f,0.5f,0.f},{0.f,0.f,0.f}};
  bool handValid[2]{true,false};
  PoseMath::Vector3 tAng{},tShift{};
  for(int i=0;i<20;++i)ts.Step({0.f,0.f,0.08f},{},{0.f,0.f,0.1f},handPos,handVel,handValid,1.f/60,0.55f,tAng,tShift);
  check(BreastPhysics::Length(tAng)>0.01f&&tShift.y>0.002f,"VR hand touch produces upward breast deformation and shift");
  handValid[0]=false;
  for(int i=0;i<240;++i)ts.Step({0.f,0.f,0.08f},{},{0.f,0.f,0.1f},handPos,handVel,handValid,1.f/60,0.55f,tAng,tShift);
  check(BreastPhysics::Length(tAng)<0.002f&&BreastPhysics::Length(tShift)<0.001f,"VR hand release settles smoothly back to rest");
 }
 {
  BreastPhysics::PaizuriSpring pR,pL;
  PoseMath::Vector3 angR{},angL{},shR{},shL{};
  for(int i=0;i<30;++i){
   pR.Step(+1.f,true,1.f,{},{0.f,0.f,0.1f},{0.f,0.6f,0.f},1.f/60,0.50f,angR,shR);
   pL.Step(-1.f,true,1.f,{},{0.f,0.f,0.1f},{0.f,0.6f,0.f},1.f/60,0.50f,angL,shL);
  }
  check(shR.x<-0.004f&&shL.x>0.004f,"paizuri squeeze pulls right breast -X and left breast +X inward");
  check(shR.y>0.008f&&shL.y>0.008f,"upward axial thrust drags both breasts strongly upward");
  check(BreastPhysics::Length(angR)>0.01f&&BreastPhysics::Length(angL)>0.01f,"paizuri produces soft rotational deformation");
  // Bottom-out pubic impact pulse from steady contact produces an upward+outward bounce kick with subtle L/R asymmetry.
  BreastPhysics::PaizuriSpring impR,impL;
  PoseMath::Vector3 iAngR{},iAngL{},iShR{},iShL{};
  for(int i=0;i<15;++i){
   impR.Step(+1.f,true,1.f,{},{0.f,0.f,0.1f},{0.f,0.f,0.f},1.f/60,0.55f,iAngR,iShR,0.f);
   impL.Step(-1.f,true,1.f,{},{0.f,0.f,0.1f},{0.f,0.f,0.f},1.f/60,0.55f,iAngL,iShL,0.f);
  }
  const float beforeImpY=iShR.y;
  float peakImpY=beforeImpY,maxAsymDiff=0.f;
  for(int i=0;i<8;++i){
   impR.Step(+1.f,true,1.f,{},{0.f,0.f,0.1f},{0.f,0.f,0.f},1.f/60,0.55f,iAngR,iShR,i==0?0.95f:0.4f);
   impL.Step(-1.f,true,1.f,{},{0.f,0.f,0.1f},{0.f,0.f,0.f},1.f/60,0.55f,iAngL,iShL,i==0?0.95f:0.4f);
   peakImpY=std::max(peakImpY,iShR.y);
   maxAsymDiff=std::max(maxAsymDiff,std::abs(iShR.y-iShL.y));
  }
  check(peakImpY>beforeImpY+0.008f&&maxAsymDiff>0.0005f,"bottom-out impact impulse kicks breasts upward with subtle organic L/R asymmetry");
  for(int i=0;i<240;++i){
   pR.Step(+1.f,false,0.f,{},{0.f,0.f,0.1f},{},1.f/60,0.50f,angR,shR);
   pL.Step(-1.f,false,0.f,{},{0.f,0.f,0.1f},{},1.f/60,0.50f,angL,shL);
  }
  check(BreastPhysics::Length(angR)<0.002f&&BreastPhysics::Length(shR)<0.001f&&
        BreastPhysics::Length(angL)<0.002f&&BreastPhysics::Length(shL)<0.001f,
        "paizuri release settles smoothly back to rest");
 }
 {
  BreastPhysics::HandCupSpring hcR,hcL;
  const PoseMath::Vector3 breastR{0.08f,0.f,0.10f},breastL{-0.08f,0.f,0.10f},chestOrigin{0.f,0.f,0.f};
  PoseMath::Vector3 angR{},angL{},shR{},shL{};
  bool valid[2]{true,true};
  // Engage palms cupping the outer underside of left & right breasts (cup center is ~7.5cm ahead of base).
  PoseMath::Vector3 palms[2]{{-0.12f,-0.02f,0.18f},{0.12f,-0.02f,0.18f}};
  for(int i=0;i<15;++i){
   hcR.Step(+1.f,true,breastR,breastL,chestOrigin,{},{0.f,0.f,0.1f},palms,valid,2,1.f/60,0.65f,false,angR,shR);
   hcL.Step(-1.f,true,breastL,breastR,chestOrigin,{},{0.f,0.f,0.1f},palms,valid,2,1.f/60,0.65f,false,angL,shL);
  }
  check(shR.x<-0.002f&&shL.x>0.002f,"outer hand cupping squeezes right breast -X and left breast +X inward");
  // Hold palms steady forward & lifted in front of the breast cups for >1s: breasts must stay adhered to the palm center.
  PoseMath::Vector3 liftedPalms[2]{{-0.07f,0.04f,0.22f},{0.07f,0.04f,0.22f}};
  for(int i=0;i<90;++i){
   hcR.Step(+1.f,true,breastR,breastL,chestOrigin,{},{0.f,0.f,0.1f},liftedPalms,valid,2,1.f/60,0.65f,false,angR,shR);
   hcL.Step(-1.f,true,breastL,breastR,chestOrigin,{},{0.f,0.f,0.1f},liftedPalms,valid,2,1.f/60,0.65f,false,angL,shL);
  }
  check(shR.y>0.012f&&shL.y>0.012f&&shR.z>0.008f&&shL.z>0.008f,"steady cupped palms keep breasts adhered forward and lifted into palm center");
  // Alternating paizuri: left hand lifts UP while right hand pushes DOWN simultaneously.
  for(int i=1;i<=15;++i){
   const float dy=0.045f*(float(i)/15.f);
   palms[0]={-0.11f,0.0f+dy,0.19f};
   palms[1]={ 0.11f,0.0f-dy,0.19f};
   hcR.Step(+1.f,true,breastR,breastL,chestOrigin,{},{0.f,0.f,0.1f},palms,valid,2,1.f/60,0.65f,false,angR,shR);
   hcL.Step(-1.f,true,breastL,breastR,chestOrigin,{},{0.f,0.f,0.1f},palms,valid,2,1.f/60,0.65f,false,angL,shL);
  }
  check(shL.y>0.008f&&shR.y<-0.008f,"alternating hands lift left breast up and press right breast down independently");
  check(angL.x*angR.x<0.f,"alternating hands produce opposite vertical pitch tilt on left vs right breast");
  // Curled gripping hand approaching from front compresses gently into chest wall (-Z) compared to behind/side grab (+Z/lift).
  BreastPhysics::HandCupSpring frontGrab,behindGrab;
  PoseMath::Vector3 grabPalm[1]{{0.08f,0.0f,0.18f}};
  bool grabValid[1]{true};
  float highGrip[1]{0.95f};
  PoseMath::Vector3 frontDir[1]{{0.f,0.f,-1.f}};
  PoseMath::Vector3 behindDir[1]{{0.f,0.f,1.f}};
  PoseMath::Vector3 fAng{},bAng{},fSh{},bSh{};
  for(int i=0;i<30;++i){
   frontGrab.Step(+1.f,true,breastR,breastL,chestOrigin,{},{0.f,0.f,0.1f},grabPalm,grabValid,1,1.f/60,0.65f,false,fAng,fSh,nullptr,nullptr,highGrip,frontDir);
   behindGrab.Step(+1.f,true,breastR,breastL,chestOrigin,{},{0.f,0.f,0.1f},grabPalm,grabValid,1,1.f/60,0.65f,false,bAng,bSh,nullptr,nullptr,highGrip,behindDir);
  }
  check(fSh.z<bSh.z-0.004f&&bSh.y>fSh.y+0.002f,"front gripping compresses inward toward chest while behind gripping lifts upward");
  // User-tunable adhesion offset shifts breasts symmetrically in X and identically in Y/Z while engaged.
  BreastPhysics::HandCupSpring offR,offL;
  PoseMath::Vector3 oAngR{},oAngL{},oShR{},oShL{};
  const PoseMath::Vector3 userOff{0.03f,0.025f,0.02f};
  for(int i=0;i<60;++i){
   offR.Step(+1.f,true,breastR,breastL,chestOrigin,{},{0.f,0.f,0.1f},liftedPalms,valid,2,1.f/60,0.65f,false,oAngR,oShR,nullptr,nullptr,nullptr,nullptr,userOff);
   offL.Step(-1.f,true,breastL,breastR,chestOrigin,{},{0.f,0.f,0.1f},liftedPalms,valid,2,1.f/60,0.65f,false,oAngL,oShL,nullptr,nullptr,nullptr,nullptr,userOff);
  }
  check(oShR.x>0.015f&&oShL.x<-0.015f&&oShR.y>0.030f&&oShR.z>0.020f,"hand-breast adhesion offset sliders shift breasts symmetrically in X and along Y/Z");
  for(int i=0;i<240;++i){
   hcR.Step(+1.f,false,breastR,breastL,chestOrigin,{},{0.f,0.f,0.1f},palms,valid,2,1.f/60,0.55f,false,angR,shR);
   hcL.Step(-1.f,false,breastL,breastR,chestOrigin,{},{0.f,0.f,0.1f},palms,valid,2,1.f/60,0.55f,false,angL,shL);
  }
  check(BreastPhysics::Length(angR)<0.002f&&BreastPhysics::Length(shR)<0.001f&&
        BreastPhysics::Length(angL)<0.002f&&BreastPhysics::Length(shL)<0.001f,
        "hand cup toggle off settles both breasts smoothly back to rest");
 }
 std::cout<<(errors?"FAIL":"PASS")<<": breast physics response and discontinuities\n";return errors?1:0;
}
