#pragma once
#include "pose_math.h"
#include <array>
namespace BreastPhysics {
inline float Length(PoseMath::Vector3 a){return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);}
inline PoseMath::Vector3 Cross(PoseMath::Vector3 a,PoseMath::Vector3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline bool Unit(PoseMath::Vector3& a){float n=Length(a);if(!std::isfinite(n)||n<.0001f)return false;a={a.x/n,a.y/n,a.z/n};return true;}
inline bool ChestFrame(PoseMath::Vector3 chest,PoseMath::Vector3 head,PoseMath::Vector3 left,PoseMath::Vector3 right,PoseMath::Quaternion& q){
 auto x=PoseMath::Vector3{right.x-left.x,right.y-left.y,right.z-left.z};auto y=PoseMath::Vector3{head.x-chest.x,head.y-chest.y,head.z-chest.z};
 if(!Unit(x)||!Unit(y))return false;auto z=Cross(x,y);if(!Unit(z))return false;y=Cross(z,x);
 float trace=x.x+y.y+z.z,s;
 if(trace>0){s=std::sqrt(trace+1)*2;q={(y.z-z.y)/s,(z.x-x.z)/s,(x.y-y.x)/s,s*.25f};}
 else if(x.x>y.y&&x.x>z.z){s=std::sqrt(1+x.x-y.y-z.z)*2;q={s*.25f,(y.x+x.y)/s,(z.x+x.z)/s,(y.z-z.y)/s};}
 else if(y.y>z.z){s=std::sqrt(1+y.y-x.x-z.z)*2;q={(y.x+x.y)/s,s*.25f,(z.y+y.z)/s,(z.x-x.z)/s};}
 else{s=std::sqrt(1+z.z-x.x-y.y)*2;q={(z.x+x.z)/s,(z.y+y.z)/s,s*.25f,(x.y-y.x)/s};}return PoseMath::Normalize(q);
}
inline PoseMath::Quaternion RotationVector(PoseMath::Vector3 a){float n=Length(a);if(n<.000001f)return {};float k=std::sin(n*.5f)/n;return {a.x*k,a.y*k,a.z*k,std::cos(n*.5f)};}
inline PoseMath::Quaternion BoneOutput(PoseMath::Quaternion base,PoseMath::Quaternion world,PoseMath::Quaternion chest,PoseMath::Vector3 angles){
 auto delta=RotationVector(angles);auto worldDelta=PoseMath::Multiply(PoseMath::Multiply(chest,delta),PoseMath::Inverse(chest));
 auto boneDelta=PoseMath::Multiply(PoseMath::Multiply(PoseMath::Inverse(world),worldDelta),world);return PoseMath::Multiply(base,boneDelta);
}
struct MotionSamples {
 struct Sample {double time=0;PoseMath::Vector3 point{};};std::array<Sample,64> history{};int count=0;double time=0;PoseMath::Vector3 estimatedVelocity{};
 void Reset(){count=0;time=0;estimatedVelocity={};}
 PoseMath::Vector3 Add(PoseMath::Vector3 point,float dt){
  time+=dt;if(count==64){for(int i=1;i<count;++i)history[i-1]=history[i];--count;}history[count++]={time,point};
  int first=0;while(first<count-1&&time-history[first].time>.12)++first;
  if(count-first<4||time-history[first].time<.045)return {};
  double matrix[3][6]{};
  for(int i=first;i<count;++i){double u=(history[i].time-time)/.12,terms[]{1,u,u*u};double p[]{double(history[i].point.x)-point.x,double(history[i].point.y)-point.y,double(history[i].point.z)-point.z};for(int r=0;r<3;++r){for(int c=0;c<3;++c)matrix[r][c]+=terms[r]*terms[c];for(int c=0;c<3;++c)matrix[r][c+3]+=terms[r]*p[c];}}
  for(int c=0;c<3;++c){int pivot=c;for(int r=c+1;r<3;++r)if(std::abs(matrix[r][c])>std::abs(matrix[pivot][c]))pivot=r;if(std::abs(matrix[pivot][c])<1e-10)return {};for(int k=0;k<6;++k)std::swap(matrix[c][k],matrix[pivot][k]);double scale=matrix[c][c];for(int k=c;k<6;++k)matrix[c][k]/=scale;for(int r=0;r<3;++r)if(r!=c){double f=matrix[r][c];for(int k=c;k<6;++k)matrix[r][k]-=f*matrix[c][k];}}
  // A step or an isolated bad sample is not a smooth chest trajectory.
  double error=0;for(int i=first;i<count;++i){double u=(history[i].time-time)/.12;double observed[]{double(history[i].point.x)-point.x,double(history[i].point.y)-point.y,double(history[i].point.z)-point.z};for(int axis=0;axis<3;++axis)error=std::max(error,std::abs(observed[axis]-(matrix[0][axis+3]+u*matrix[1][axis+3]+u*u*matrix[2][axis+3])));}
  if(error>.012){Reset();history[count++]={time,point};return {};}
  estimatedVelocity={float(matrix[1][3]/.12),float(matrix[1][4]/.12),float(matrix[1][5]/.12)};
  return {float(2*matrix[2][3]/(.12*.12)),float(2*matrix[2][4]/(.12*.12)),float(2*matrix[2][5]/(.12*.12))};
 }
};
struct DirectionalResponse {
 bool ready=false;PoseMath::Vector3 previous{},previousVelocity{},filteredAcceleration{},filteredMotionVelocity{},angle{},velocity{};PoseMath::Quaternion previousRotation{};
 MotionSamples samples;bool wasPaused=false;
 void Reset(){*this=DirectionalResponse{};}
 PoseMath::Vector3 Step(PoseMath::Vector3 origin,PoseMath::Quaternion chest,PoseMath::Vector3 lever,float dt,float hz,float damping,float limit,bool paused,float speedLag=0){
  if(!PoseMath::Finite(origin)||!PoseMath::Normalize(chest)||!std::isfinite(dt)||dt<=0||dt>.15f){Reset();return {};}
  auto offset=PoseMath::Rotate(chest,lever);auto point=PoseMath::Vector3{origin.x+offset.x,origin.y+offset.y,origin.z+offset.z};
  auto arm=lever;
  if(!Unit(arm))arm={0,0,1};
  // The authored upright rig already carries its standing weight.
  const auto down=PoseMath::Rotate(PoseMath::Inverse(chest),{0,-1,0});
  const auto load=Cross(arm,{down.x,down.y+1.f,down.z});
  const float compliance=.45f*limit;
  const PoseMath::Vector3 rest{compliance*load.x,compliance*load.y,compliance*load.z};
  if(!ready){angle=rest;ready=true;previous=point;previousRotation=chest;wasPaused=paused;samples.Add(point,dt);return rest;}
  auto d=PoseMath::Vector3{point.x-previous.x,point.y-previous.y,point.z-previous.z};auto rotation=PoseMath::Multiply(PoseMath::Inverse(previousRotation),chest);
  if(Length(d)>.5f||std::abs(rotation.w)<.866f){Reset();return rest;}
  if(paused!=wasPaused){samples.Reset();wasPaused=paused;}
  auto a=paused?PoseMath::Vector3{}:samples.Add(point,dt);
  previous=point;previousRotation=chest;
  float blend=1-std::exp(-dt/.08f);auto filter=[&](float& f,float raw){f+=((paused?0:std::clamp(raw,-30.f,30.f))-f)*blend;};filter(filteredAcceleration.x,a.x);filter(filteredAcceleration.y,a.y);filter(filteredAcceleration.z,a.z);
  auto smoothSpeed=[&](float& f,float raw){f+=((paused?0:std::clamp(raw,-1.f,1.f))-f)*blend;};smoothSpeed(filteredMotionVelocity.x,samples.estimatedVelocity.x);smoothSpeed(filteredMotionVelocity.y,samples.estimatedVelocity.y);smoothSpeed(filteredMotionVelocity.z,samples.estimatedVelocity.z);
  auto local=PoseMath::Rotate(PoseMath::Inverse(chest),filteredAcceleration);
  auto torque=Cross(arm,{-local.x,-local.y,-local.z});float strength=limit/9.81f;auto target=rest;
  if(!paused){target.x+=torque.x*strength;target.y+=torque.y*strength;target.z+=torque.z*strength;}
  float magnitude=Length(target);if(magnitude>limit)target={target.x*limit/magnitude,target.y*limit/magnitude,target.z*limit/magnitude};
  float w=6.2831853f*std::clamp(hz,.5f,5.f);int steps=std::max(1,int(std::ceil(dt/.008f)));float h=dt/steps;
  auto advance=[&](float& x,float& vstate,float t){vstate+=(w*w*(t-x)-2*std::clamp(damping,.2f,2.f)*w*vstate)*h;x+=vstate*h;};
  for(int n=0;n<steps;++n){advance(angle.x,velocity.x,target.x);advance(angle.y,velocity.y,target.y);advance(angle.z,velocity.z,target.z);float length=Length(angle);if(length>limit){angle={angle.x*limit/length,angle.y*limit/length,angle.z*limit/length};velocity={};}}
  // Smoothed drag is a relative deformation, separate from spring rebound.
  // Passing it through the spring again would invert its phase near resonance.
  auto output=angle;if(speedLag>0){auto motion=PoseMath::Rotate(PoseMath::Inverse(chest),filteredMotionVelocity);auto drag=Cross(arm,{-motion.x,-motion.y,-motion.z});float gain=limit*speedLag/.25f;output={output.x+drag.x*gain,output.y+drag.y*gain,output.z+drag.z*gain};}
  float outputLength=Length(output);if(outputLength>limit)output={output.x*limit/outputLength,output.y*limit/outputLength,output.z*limit/outputLength};return output;
 }
};
// Imported clips have no locomotion gait state. Drive a calibrated oscillator
// from actual chest motion instead of treating the clip as native idle/jump.
struct AnimationResponse {
 bool ready=false;PoseMath::Vector3 previous{};PoseMath::Quaternion previousRotation{};
 float amplitude=0,phase=0,activity=0;
 void Reset(){*this=AnimationResponse{};}
 float Step(PoseMath::Vector3 p,PoseMath::Quaternion q,float dt,float up,float down,float frequency,float attack,float release,bool paused){
  if(!PoseMath::Finite(p)||!PoseMath::Normalize(q)||!std::isfinite(dt)||dt<=0||dt>.15f){Reset();return 0;}
  if(!ready){ready=true;previous=p;previousRotation=q;return 0;}
  auto d=PoseMath::Vector3{p.x-previous.x,p.y-previous.y,p.z-previous.z};float distance=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);
  auto rotation=PoseMath::Multiply(PoseMath::Inverse(previousRotation),q);float cosine=std::clamp(std::abs(rotation.w),0.f,1.f);
  previous=p;previousRotation=q;
  if(distance>.5f||cosine<.866f){Reset();return 0;}
  float angular=2*std::atan2(std::sqrt(rotation.x*rotation.x+rotation.y*rotation.y+rotation.z*rotation.z),cosine)/dt;
  activity=paused?0:std::clamp((distance/dt+angular*.25f)/.1f,0.f,1.f);
  float tau=activity>amplitude?attack:release;
  amplitude+=(activity-amplitude)*(1-std::exp(-dt/std::max(.02f,tau)));
  if(!paused)phase=std::fmod(phase+dt*6.2831853f*std::clamp(frequency,.5f,5.f),6.2831853f);
  float wave=std::sin(phase);return amplitude*wave*(wave>=0?up:down)*.01745329252f;
 }
};
// Animation-driven inertial response. Character calibration is supplied separately.
struct Spring {
 float angle=0,velocity=0,previousVelocity=0;bool ready=false;
 PoseMath::Vector3 previous{};PoseMath::Quaternion previousRotation{};
 void Reset(){*this=Spring{};}
 float Step(PoseMath::Vector3 p,PoseMath::Quaternion q,float dt,float hz,float damping,float limit,float gain,bool paused=false){
  if(!PoseMath::Finite(p)||!PoseMath::Normalize(q)||!std::isfinite(dt)||dt<=0||dt>.15f){Reset();return 0;}
  if(!ready){previous=p;previousRotation=q;ready=true;return 0;}
  auto d=PoseMath::Vector3{p.x-previous.x,p.y-previous.y,p.z-previous.z};
  auto rotation=PoseMath::Multiply(PoseMath::Inverse(previousRotation),q);
  if(rotation.w<0)rotation={-rotation.x,-rotation.y,-rotation.z,-rotation.w};
  if(d.x*d.x+d.y*d.y+d.z*d.z>.25f||std::abs(rotation.w)<.866f){Reset();return 0;}
  auto local=PoseMath::Rotate(PoseMath::Inverse(q),d);
  float speed=paused?0:(local.y+local.z*.5f+rotation.x*.15f)/dt;
  float acceleration=std::clamp((speed-previousVelocity)/dt,-20.f,20.f);
  previous=p;previousRotation=q;previousVelocity=speed;
  float w=6.2831853f*std::clamp(hz,.5f,5.f),force=paused?0:-acceleration*gain;
  int steps=std::max(1,int(std::ceil(dt/.008f)));float h=dt/steps;
  for(int i=0;i<steps;++i){velocity+=(force-w*w*angle-2*std::clamp(damping,.2f,2.f)*w*velocity)*h;angle+=velocity*h;float clamped=std::clamp(angle,-limit,limit);if(clamped!=angle)velocity=0;angle=clamped;}
  return angle;
 }
};
// Interactive soft-body spring for VR hand-to-breast touch ("fondle/squish/jiggle").
struct TouchSpring {
 PoseMath::Vector3 angle{};
 PoseMath::Vector3 angleVel{};
 PoseMath::Vector3 shift{};
 PoseMath::Vector3 shiftVel{};
 void Reset(){*this=TouchSpring{};}
 void Step(
  const PoseMath::Vector3& breastWorld,
  const PoseMath::Quaternion& chestFrame,
  const PoseMath::Vector3& lever,
  const PoseMath::Vector3 handPos[2],
  const PoseMath::Vector3 handVel[2],
  const bool handValid[2],
  float dt,
  float angleLimit,
  PoseMath::Vector3& outAngle,
  PoseMath::Vector3& outWorldShift){
  outAngle={};outWorldShift={};
  if(!PoseMath::Finite(breastWorld)||!std::isfinite(dt)||dt<=0.f||dt>.15f){Reset();return;}
  PoseMath::Quaternion frame=chestFrame;
  if(!PoseMath::Normalize(frame)){Reset();return;}
  const auto invFrame=PoseMath::Inverse(frame);
  PoseMath::Vector3 arm=lever;
  if(!Unit(arm))arm={0,0,1};

  constexpr float kTouchRadius=0.125f;
  constexpr float kMaxShift=0.038f;
  PoseMath::Vector3 targetAngle{};
  PoseMath::Vector3 targetShiftLocal{};
  for(int h=0;h<2;++h){
   if(!handValid[h]||!PoseMath::Finite(handPos[h]))continue;
   const PoseMath::Vector3 diff{
    breastWorld.x-handPos[h].x,
    breastWorld.y-handPos[h].y,
    breastWorld.z-handPos[h].z
   };
   const float dist=Length(diff);
   if(dist>=kTouchRadius)continue;
   const float pen=std::clamp((kTouchRadius-dist)/kTouchRadius,0.f,1.f);
   PoseMath::Vector3 pushDir=diff;
   if(!Unit(pushDir))pushDir=PoseMath::Rotate(frame,{0,0,-1});
   const PoseMath::Vector3 pushLocal=PoseMath::Rotate(invFrame,pushDir);
   PoseMath::Vector3 velLocal{};
   if(PoseMath::Finite(handVel[h])){
    velLocal=PoseMath::Rotate(invFrame,{
     std::clamp(handVel[h].x,-2.5f,2.5f),
     std::clamp(handVel[h].y,-2.5f,2.5f),
     std::clamp(handVel[h].z,-2.5f,2.5f)
    });
   }
   const PoseMath::Vector3 forceLocal{
    pushLocal.x*pen*1.35f+velLocal.x*pen*0.32f,
    pushLocal.y*pen*1.35f+velLocal.y*pen*0.32f,
    pushLocal.z*pen*1.35f+velLocal.z*pen*0.32f
   };
   const PoseMath::Vector3 torque=Cross(arm,forceLocal);
   targetAngle.x+=torque.x*angleLimit*1.15f;
   targetAngle.y+=torque.y*angleLimit*1.15f;
   targetAngle.z+=torque.z*angleLimit*0.65f;
   targetShiftLocal.x+=pushLocal.x*pen*kMaxShift+velLocal.x*pen*0.008f;
   targetShiftLocal.y+=pushLocal.y*pen*kMaxShift+velLocal.y*pen*0.008f;
   targetShiftLocal.z+=pushLocal.z*pen*kMaxShift+velLocal.z*pen*0.008f;
  }
  const float tAngMag=Length(targetAngle);
  if(tAngMag>angleLimit&&tAngMag>1e-5f){
   targetAngle={targetAngle.x*angleLimit/tAngMag,targetAngle.y*angleLimit/tAngMag,targetAngle.z*angleLimit/tAngMag};
  }
  const float tShMag=Length(targetShiftLocal);
  if(tShMag>kMaxShift&&tShMag>1e-5f){
   targetShiftLocal={targetShiftLocal.x*kMaxShift/tShMag,targetShiftLocal.y*kMaxShift/tShMag,targetShiftLocal.z*kMaxShift/tShMag};
  }
  const float w=6.2831853f*3.1f;
  const float damp=0.45f;
  const int steps=std::max(1,int(std::ceil(dt/.008f)));
  const float h=dt/float(steps);
  auto adv=[&](float& x,float& v,float t){v+=(w*w*(t-x)-2.f*damp*w*v)*h;x+=v*h;};
  for(int n=0;n<steps;++n){
   adv(angle.x,angleVel.x,targetAngle.x);
   adv(angle.y,angleVel.y,targetAngle.y);
   adv(angle.z,angleVel.z,targetAngle.z);
   adv(shift.x,shiftVel.x,targetShiftLocal.x);
   adv(shift.y,shiftVel.y,targetShiftLocal.y);
   adv(shift.z,shiftVel.z,targetShiftLocal.z);
   const float aLen=Length(angle);
   if(aLen>angleLimit&&aLen>1e-5f){
    angle={angle.x*angleLimit/aLen,angle.y*angleLimit/aLen,angle.z*angleLimit/aLen};
    angleVel={};
   }
   const float sLen=Length(shift);
   if(sLen>kMaxShift&&sLen>1e-5f){
    shift={shift.x*kMaxShift/sLen,shift.y*kMaxShift/sLen,shift.z*kMaxShift/sLen};
    shiftVel={};
   }
  }
  outAngle=angle;
  outWorldShift=PoseMath::Rotate(frame,shift);
 }
};

// Interactive soft-body squeeze + sliding friction spring for Paizuri (chest attachment).
// side = +1 for right breast (+X in ChestFrame), -1 for left breast (-X in ChestFrame).
struct PaizuriSpring {
 PoseMath::Vector3 angle{};
 PoseMath::Vector3 angleVel{};
 PoseMath::Vector3 shift{};
 PoseMath::Vector3 shiftVel{};
 float prevImpact=0.f;
 void Reset(){*this=PaizuriSpring{};}
 void Step(
  float side,
  bool active,
  float engagement,
  const PoseMath::Quaternion& chestFrame,
  const PoseMath::Vector3& lever,
  const PoseMath::Vector3& relativeShaftVelWorld,
  float dt,
  float angleLimit,
  PoseMath::Vector3& outAngle,
  PoseMath::Vector3& outWorldShift,
  float impactImpulse=0.f){
  outAngle={};outWorldShift={};
  if(!std::isfinite(dt)||dt<=0.f||dt>.15f){Reset();return;}
  PoseMath::Quaternion frame=chestFrame;
  if(!PoseMath::Normalize(frame)){Reset();return;}
  const auto invFrame=PoseMath::Inverse(frame);
  PoseMath::Vector3 arm=lever;
  if(!Unit(arm))arm={0,0,1};

  constexpr float kMaxShift=0.044f;
  const float effEng=active?std::clamp(engagement,0.f,1.f):0.f;
  const float asym=(side>=0.f)?1.0f:0.90f;
  PoseMath::Vector3 targetAngle{};
  PoseMath::Vector3 targetShiftLocal{};

  const float clampedImpact=active&&std::isfinite(impactImpulse)?std::clamp(impactImpulse,0.f,1.f):0.f;
  // Inject a fleshy outward+upward bounce kick on rising impact edge (pubic/pelvis bottom-out during passive paizuri).
  if(clampedImpact>prevImpact+0.03f&&effEng>0.05f){
   const float kick=(clampedImpact-prevImpact)*effEng*asym;
   shiftVel.x+=side*kick*0.24f;
   shiftVel.y+=kick*0.42f;
   shiftVel.z+=kick*0.18f;
   const PoseMath::Vector3 kickTorque=Cross(arm,{side*kick*1.8f,kick*3.0f,kick*1.0f});
   angleVel.x+=kickTorque.x*3.0f;
   angleVel.y+=kickTorque.y*2.4f;
   angleVel.z+=kickTorque.z*1.3f;
  }
  prevImpact=clampedImpact;

  if(effEng>0.001f){
   // 1) Inward cleavage squeeze: pull right (+1) toward -X, left (-1) toward +X, with slight forward plump (+Z).
   const float inwardSign=(side>=0.f)?-1.f:1.f;
   PoseMath::Vector3 velLocal{};
   if(PoseMath::Finite(relativeShaftVelWorld)){
    velLocal=PoseMath::Rotate(invFrame,{
     std::clamp(relativeShaftVelWorld.x,-2.2f,2.2f),
     std::clamp(relativeShaftVelWorld.y,-2.4f,2.4f),
     std::clamp(relativeShaftVelWorld.z,-2.0f,2.0f)
    });
   }
   const float rubMag=std::clamp(std::abs(velLocal.y)+std::abs(velLocal.z)*0.65f,0.f,2.0f);
   // Slight outward parting pulse when shaft slides rapidly through cleavage, while staying squeezed around it.
   const float spreadPulse=std::clamp(rubMag*0.38f+clampedImpact*0.35f,0.f,0.65f);
   const float squeezeShiftX=inwardSign*effEng*(0.018f-0.008f*spreadPulse);
   const float frictionShiftY=std::clamp(velLocal.y*0.036f+clampedImpact*0.010f*asym,-0.028f,0.028f)*effEng;
   const float plumpShiftZ=effEng*(0.005f+0.006f*spreadPulse)+std::clamp(velLocal.z*0.020f,-0.014f,0.020f)*effEng;

   targetShiftLocal={squeezeShiftX,frictionShiftY,plumpShiftZ};

   // Torque from inward pinch + vertical/axial sliding friction creates natural soft-tissue tilt and rebound.
   const PoseMath::Vector3 forceLocal{
    inwardSign*effEng*(0.54f-0.22f*spreadPulse)+velLocal.x*effEng*0.22f,
    std::clamp(velLocal.y*0.95f+clampedImpact*0.45f*asym,-1.45f,1.45f)*effEng,
    std::clamp(velLocal.z*0.50f,-0.75f,0.75f)*effEng
   };
   const PoseMath::Vector3 torque=Cross(arm,forceLocal);
   const float maxAng=std::max(angleLimit,0.55f);
   targetAngle={
    torque.x*maxAng*0.95f,
    torque.y*maxAng*0.85f,
    torque.z*maxAng*0.45f
   };
   const float tAngMag=Length(targetAngle);
   if(tAngMag>maxAng&&tAngMag>1e-5f){
    targetAngle={targetAngle.x*maxAng/tAngMag,targetAngle.y*maxAng/tAngMag,targetAngle.z*maxAng/tAngMag};
   }
   const float tShMag=Length(targetShiftLocal);
   if(tShMag>kMaxShift&&tShMag>1e-5f){
    targetShiftLocal={targetShiftLocal.x*kMaxShift/tShMag,targetShiftLocal.y*kMaxShift/tShMag,targetShiftLocal.z*kMaxShift/tShMag};
   }
  }

  const float maxAng=std::max(angleLimit,0.55f);
  const float w=6.2831853f*((side>=0.f)?3.35f:3.10f);
  const float damp=0.38f;
  const int steps=std::max(1,int(std::ceil(dt/.008f)));
  const float h=dt/float(steps);
  auto adv=[&](float& x,float& v,float t){v+=(w*w*(t-x)-2.f*damp*w*v)*h;x+=v*h;};
  for(int n=0;n<steps;++n){
   adv(angle.x,angleVel.x,targetAngle.x);
   adv(angle.y,angleVel.y,targetAngle.y);
   adv(angle.z,angleVel.z,targetAngle.z);
   adv(shift.x,shiftVel.x,targetShiftLocal.x);
   adv(shift.y,shiftVel.y,targetShiftLocal.y);
   adv(shift.z,shiftVel.z,targetShiftLocal.z);
   const float aLen=Length(angle);
   if(aLen>maxAng&&aLen>1e-5f){
    angle={angle.x*maxAng/aLen,angle.y*maxAng/aLen,angle.z*maxAng/aLen};
    angleVel={};
   }
   const float sLen=Length(shift);
   if(sLen>kMaxShift&&sLen>1e-5f){
    shift={shift.x*kMaxShift/sLen,shift.y*kMaxShift/sLen,shift.z*kMaxShift/sLen};
    shiftVel={};
   }
  }
  outAngle=angle;
  outWorldShift=PoseMath::Rotate(frame,shift);
 }
};

// Independent per-breast soft-body cupping/rubbing spring driven by nearby character palms.
// side = +1 for right breast (+X in ChestFrame), -1 for left breast (-X in ChestFrame).
struct HandCupSpring {
 bool engaged=false;
 int activeHand=-1;
 PoseMath::Vector3 baselineLocal{};
 PoseMath::Vector3 prevPalmLocal{};
 PoseMath::Vector3 smoothVelLocal{};
 PoseMath::Vector3 angle{};
 PoseMath::Vector3 angleVel{};
 PoseMath::Vector3 shift{};
 PoseMath::Vector3 shiftVel{};
 void Reset(){*this=HandCupSpring{};}
 void Step(
  float side,
  bool enabled,
  const PoseMath::Vector3& breastWorld,
  const PoseMath::Vector3& otherBreastWorld,
  const PoseMath::Vector3& chestOrigin,
  const PoseMath::Quaternion& chestFrame,
  const PoseMath::Vector3& lever,
  const PoseMath::Vector3* palmPos,
  const bool* palmValid,
  int palmCount,
  float dt,
  float angleLimit,
  bool paused,
  PoseMath::Vector3& outAngle,
  PoseMath::Vector3& outWorldShift,
  const PoseMath::Vector3* breastCupWorld=nullptr,
  const PoseMath::Vector3* otherBreastCupWorld=nullptr,
  const float* palmGrip=nullptr,
  const PoseMath::Vector3* palmDirWorld=nullptr,
  const PoseMath::Vector3& adhereOffsetMeters={}){
  outAngle={};outWorldShift={};
  if(!PoseMath::Finite(breastWorld)||!PoseMath::Finite(chestOrigin)||!std::isfinite(dt)||dt<=0.f||dt>.15f){Reset();return;}
  PoseMath::Quaternion frame=chestFrame;
  if(!PoseMath::Normalize(frame)){Reset();return;}
  const auto invFrame=PoseMath::Inverse(frame);
  PoseMath::Vector3 arm=lever;
  if(!Unit(arm))arm={0,0,1};

  constexpr float kReach=0.22f;
  const PoseMath::Vector3 userOff{
   std::isfinite(adhereOffsetMeters.x)?std::clamp(adhereOffsetMeters.x,-0.08f,0.08f):0.f,
   std::isfinite(adhereOffsetMeters.y)?std::clamp(adhereOffsetMeters.y,-0.08f,0.08f):0.f,
   std::isfinite(adhereOffsetMeters.z)?std::clamp(adhereOffsetMeters.z,-0.08f,0.08f):0.f
  };
  const float kMaxShift=std::min(0.115f,0.058f+Length(userOff));
  constexpr float kDefaultCupDepth=0.075f;
  const float maxAng=std::max(angleLimit,0.65f);

  const PoseMath::Vector3 defaultCupOffset=PoseMath::Rotate(frame,{0.f,0.f,kDefaultCupDepth});
  const PoseMath::Vector3 cupWorld=(breastCupWorld&&PoseMath::Finite(*breastCupWorld))
   ?*breastCupWorld
   :PoseMath::Vector3{breastWorld.x+defaultCupOffset.x,breastWorld.y+defaultCupOffset.y,breastWorld.z+defaultCupOffset.z};
  const bool hasOther=PoseMath::Finite(otherBreastWorld);
  const PoseMath::Vector3 otherCupWorld=(otherBreastCupWorld&&PoseMath::Finite(*otherBreastCupWorld))
   ?*otherBreastCupWorld
   :PoseMath::Vector3{otherBreastWorld.x+defaultCupOffset.x,otherBreastWorld.y+defaultCupOffset.y,otherBreastWorld.z+defaultCupOffset.z};

  int bestHand=-1;
  float bestWeight=0.f;
  PoseMath::Vector3 bestPalmLocal{};
  const PoseMath::Vector3 cupLocal=PoseMath::Rotate(invFrame,{cupWorld.x-chestOrigin.x,cupWorld.y-chestOrigin.y,cupWorld.z-chestOrigin.z});

  if(enabled&&palmPos&&palmValid&&palmCount>0){
   for(int h=0;h<palmCount;++h){
    if(!palmValid[h]||!PoseMath::Finite(palmPos[h]))continue;
    const PoseMath::Vector3 dThis{palmPos[h].x-cupWorld.x,palmPos[h].y-cupWorld.y,palmPos[h].z-cupWorld.z};
    const float distThis=Length(dThis);
    if(distThis>=kReach)continue;
    float sideFactor=1.f;
    if(hasOther){
     const PoseMath::Vector3 dOther{palmPos[h].x-otherCupWorld.x,palmPos[h].y-otherCupWorld.y,palmPos[h].z-otherCupWorld.z};
     const float distOther=Length(dOther);
     if(distThis>distOther+0.015f){
      sideFactor=std::clamp(1.f-(distThis-(distOther+0.015f))/0.035f,0.f,1.f);
     }
    }
    const float raw=std::clamp((kReach-distThis)/kReach,0.f,1.f);
    const float weight=raw*raw*(3.f-2.f*raw)*sideFactor;
    if(weight>bestWeight){
     bestWeight=weight;
     bestHand=h;
     bestPalmLocal=PoseMath::Rotate(invFrame,{palmPos[h].x-chestOrigin.x,palmPos[h].y-chestOrigin.y,palmPos[h].z-chestOrigin.z});
    }
   }
  }

  PoseMath::Vector3 targetShiftLocal{};
  PoseMath::Vector3 targetAngle{};
  if(bestHand>=0&&bestWeight>0.01f){
   const bool switched=(!engaged||activeHand!=bestHand);
   const float jumpDist=switched?0.f:Length({bestPalmLocal.x-prevPalmLocal.x,bestPalmLocal.y-prevPalmLocal.y,bestPalmLocal.z-prevPalmLocal.z});
   if(switched||jumpDist>0.18f){
    engaged=true;
    activeHand=bestHand;
    baselineLocal=bestPalmLocal;
    prevPalmLocal=bestPalmLocal;
    smoothVelLocal={};
   }else{
    PoseMath::Vector3 rawVel{};
    if(!paused){
     rawVel={
      std::clamp((bestPalmLocal.x-prevPalmLocal.x)/dt,-2.0f,2.0f),
      std::clamp((bestPalmLocal.y-prevPalmLocal.y)/dt,-2.0f,2.0f),
      std::clamp((bestPalmLocal.z-prevPalmLocal.z)/dt,-2.0f,2.0f)
     };
     const float baseAlpha=1.f-std::exp(-dt/0.45f);
     baselineLocal={
      baselineLocal.x+(bestPalmLocal.x-baselineLocal.x)*baseAlpha,
      baselineLocal.y+(bestPalmLocal.y-baselineLocal.y)*baseAlpha,
      baselineLocal.z+(bestPalmLocal.z-baselineLocal.z)*baseAlpha
     };
    }
    const float velAlpha=1.f-std::exp(-dt/0.045f);
    smoothVelLocal={
     smoothVelLocal.x+(rawVel.x-smoothVelLocal.x)*velAlpha,
     smoothVelLocal.y+(rawVel.y-smoothVelLocal.y)*velAlpha,
     smoothVelLocal.z+(rawVel.z-smoothVelLocal.z)*velAlpha
    };
    prevPalmLocal=bestPalmLocal;
   }

   const PoseMath::Vector3 cupToPalm{
    bestPalmLocal.x-cupLocal.x,
    bestPalmLocal.y-cupLocal.y,
    bestPalmLocal.z-cupLocal.z
   };
   const PoseMath::Vector3 delta{
    bestPalmLocal.x-baselineLocal.x,
    bestPalmLocal.y-baselineLocal.y,
    bestPalmLocal.z-baselineLocal.z
   };
   const float grip=(palmGrip&&std::isfinite(palmGrip[bestHand]))?std::clamp(palmGrip[bestHand],0.f,1.f):0.f;
   float frontApproach=0.f;
   if(palmDirWorld&&PoseMath::Finite(palmDirWorld[bestHand])){
    const PoseMath::Vector3 dirLocal=PoseMath::Rotate(invFrame,palmDirWorld[bestHand]);
    if(dirLocal.z<-0.20f)frontApproach=std::clamp((-dirLocal.z-0.20f)/0.65f,0.f,1.f);
   }
   const float gripScale=1.f+0.25f*grip;
   const float inwardSign=(side>=0.f)?-1.f:1.f;
   const float outerOffset=cupToPalm.x*side;
   // When palm cups from outside, compress inward toward cleavage instead of pulling breasts apart;
   // when palm is centered/inward, adhere smoothly toward the palm center.
   const float outerFactor=std::clamp((outerOffset+0.025f)/0.085f,0.f,1.f);
   const float gripSqueezeIn=inwardSign*grip*(0.008f+0.004f*(1.f-frontApproach));
   const float adhereX=(outerOffset<0.f)
    ?std::clamp(cupToPalm.x*0.72f*gripScale+gripSqueezeIn*0.5f,-0.040f,0.040f)
    :(inwardSign*outerFactor*0.018f+gripSqueezeIn);
   const float gripLiftY=grip*(1.f-frontApproach)*0.009f;
   const float adhereY=std::clamp(cupToPalm.y*0.78f*gripScale+gripLiftY,-0.048f,0.048f);
   const float frontCompressZ=-frontApproach*(0.005f+0.011f*grip);
   const float adhereZ=std::clamp(cupToPalm.z*0.52f+frontCompressZ,-0.020f,0.036f);

   const float limX=0.042f+std::abs(userOff.x);
   const float limY=0.050f+std::abs(userOff.y);
   const float limZLo=0.022f+std::abs(userOff.z);
   const float limZHi=0.038f+std::abs(userOff.z);
   targetShiftLocal={
    std::clamp((adhereX+side*userOff.x+delta.x*0.42f+smoothVelLocal.x*0.020f)*bestWeight,-limX,limX),
    std::clamp((adhereY+userOff.y+delta.y*0.50f+smoothVelLocal.y*0.030f)*bestWeight,-limY,limY),
    std::clamp((adhereZ+userOff.z+delta.z*0.30f+smoothVelLocal.z*0.014f)*bestWeight,-limZLo,limZHi)
   };

   const PoseMath::Vector3 forceLocal{
    targetShiftLocal.x/0.026f,
    targetShiftLocal.y/0.026f,
    targetShiftLocal.z/0.026f
   };
   const PoseMath::Vector3 torque=Cross(arm,forceLocal);
   targetAngle={
    torque.x*maxAng*0.92f,
    torque.y*maxAng*0.82f,
    torque.z*maxAng*0.42f
   };
   const float tAngMag=Length(targetAngle);
   if(tAngMag>maxAng&&tAngMag>1e-5f){
    targetAngle={targetAngle.x*maxAng/tAngMag,targetAngle.y*maxAng/tAngMag,targetAngle.z*maxAng/tAngMag};
   }
   const float tShMag=Length(targetShiftLocal);
   if(tShMag>kMaxShift&&tShMag>1e-5f){
    targetShiftLocal={targetShiftLocal.x*kMaxShift/tShMag,targetShiftLocal.y*kMaxShift/tShMag,targetShiftLocal.z*kMaxShift/tShMag};
   }
  }else{
   engaged=false;
   activeHand=-1;
   smoothVelLocal={};
  }

  const float w=6.2831853f*4.6f;
  const float damp=0.58f;
  const int steps=std::max(1,int(std::ceil(dt/.008f)));
  const float stepH=dt/float(steps);
  auto adv=[&](float& x,float& v,float t){v+=(w*w*(t-x)-2.f*damp*w*v)*stepH;x+=v*stepH;};
  for(int n=0;n<steps;++n){
   adv(angle.x,angleVel.x,targetAngle.x);
   adv(angle.y,angleVel.y,targetAngle.y);
   adv(angle.z,angleVel.z,targetAngle.z);
   adv(shift.x,shiftVel.x,targetShiftLocal.x);
   adv(shift.y,shiftVel.y,targetShiftLocal.y);
   adv(shift.z,shiftVel.z,targetShiftLocal.z);
   const float aLen=Length(angle);
   if(aLen>maxAng&&aLen>1e-5f){
    angle={angle.x*maxAng/aLen,angle.y*maxAng/aLen,angle.z*maxAng/aLen};
    angleVel={};
   }
   const float sLen=Length(shift);
   if(sLen>kMaxShift&&sLen>1e-5f){
    shift={shift.x*kMaxShift/sLen,shift.y*kMaxShift/sLen,shift.z*kMaxShift/sLen};
    shiftVel={};
   }
  }
  outAngle=angle;
  outWorldShift=PoseMath::Rotate(frame,shift);
 }
};
}
