#pragma once
#include "pose_math.h"
#include <array>
#include <string_view>
#include <vector>

namespace MouthContact {
using PoseMath::Vector3;
inline Vector3 Add(Vector3 a,Vector3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vector3 Subtract(Vector3 a,Vector3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vector3 Scale(Vector3 a,float scale){return {a.x*scale,a.y*scale,a.z*scale};}
inline float Dot(Vector3 a,Vector3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline Vector3 Cross(Vector3 a,Vector3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline float Length(Vector3 a){return std::sqrt(Dot(a,a));}
inline bool Normalize(Vector3& a){
 auto length=Length(a);
 if(!std::isfinite(length)||length<.0001f)return false;
 a=Scale(a,1/length);
 return true;
}
struct Entrance {
 Vector3 center,right,up,outward;
 float width=.015f,height=.0045f,gap=0;
};
struct Probe {Vector3 base,tip;};

enum class Attachment {Off,Mouth,Pelvis,LeftHand,RightHand,Chest,Foot,Armpit};
inline constexpr std::array<std::string_view,8> AttachmentKeys{"off","mouth","pelvis","left_hand","right_hand","chest","foot","armpit"};
inline std::string_view AttachmentKey(Attachment target){return AttachmentKeys[static_cast<size_t>(target)];}
inline constexpr size_t AttachmentCount=AttachmentKeys.size()-1;
inline constexpr std::array<float,3> AttachmentOffsetLimits{5,10,10};
inline constexpr std::array<float,3> FootAttachmentOffsetLimits{20,25,25};
inline constexpr float FootClearanceMinCm=-15.f,FootClearanceMaxCm=20.f;
inline constexpr float AttachmentOffsetLimit(size_t targetIndex,int axis){
 if(axis<0||axis>=3)return 0.f;
 return targetIndex==5?FootAttachmentOffsetLimits[axis]:AttachmentOffsetLimits[axis];
}
inline constexpr unsigned long long AttachmentMarkerMs=5000;
inline bool AttachmentMarkerVisible(unsigned long long now,unsigned long long expires){return now<expires;}
using AttachmentOffset=std::array<float,3>;
using AttachmentOffsets=std::array<AttachmentOffset,AttachmentCount>;

struct AttachmentAxes {Vector3 right,up,forward;};
inline Vector3 OffsetAnchor(Vector3 anchor,const AttachmentAxes& axes,const AttachmentOffset& cm){
 return Add(anchor,Scale(Add(Scale(axes.right,cm[0]),Add(Scale(axes.up,cm[1]),Scale(axes.forward,cm[2]))),.01f));
}

inline Vector3 ProjectToTipDepth(const Entrance& mouth,const Probe& probe,Vector3 target){
 const auto shaft=Subtract(probe.tip,probe.base);
 const float axial=Dot(shaft,mouth.outward);
 const auto radial=Subtract(shaft,Scale(mouth.outward,axial));
 const auto center=Subtract(probe.tip,radial);
 auto direction=Subtract(target,center);
 direction=Subtract(direction,Scale(mouth.outward,Dot(direction,mouth.outward)));
 return Normalize(direction)?Add(center,Scale(direction,Length(radial))):probe.tip;
}

enum class FollowGate {Accepted,Invalid,Distance,Behind,Lateral,Reach};
inline const char* FollowGateName(FollowGate gate){
 switch(gate){
 case FollowGate::Accepted:return "accepted";
 case FollowGate::Invalid:return "invalid";
 case FollowGate::Distance:return "distance";
 case FollowGate::Behind:return "behind";
 case FollowGate::Lateral:return "lateral";
 case FollowGate::Reach:return "reach";
 }
 return "invalid";
}

inline FollowGate FollowTarget(const Entrance& mouth,const Probe& probe,bool engaged,Vector3& offset,bool aimAtOpening=false){
 offset={};
 if(!Finite(mouth.center)||!Finite(mouth.outward)||!Finite(mouth.right)||!Finite(mouth.up))return FollowGate::Invalid;
 auto entry=Subtract(probe.tip,mouth.center);
 const float distance=Length(entry),length=Length(Subtract(probe.tip,probe.base));
 if(!std::isfinite(distance)||!std::isfinite(length)||length<.015f)return FollowGate::Invalid;
 if(distance>(engaged?.145f:.095f))return FollowGate::Distance;
 const float baseFront=Dot(Subtract(probe.base,mouth.center),mouth.outward);
 const float tipFront=Dot(entry,mouth.outward);
 const bool atLips=Length(entry)<.024f&&std::abs(tipFront)<.018f;
 // An oblique pose can put the base behind the lip plane while the tip
 // approaches the opening. Reject a deep rear approach, not a tilted head.
 if(!atLips&&(baseFront<-.085f||(baseFront<-.025f&&tipFront<-.035f)))return FollowGate::Behind;
 const float sideMargin=aimAtOpening?.060f:.025f;
 const float verticalMargin=aimAtOpening?.075f:.040f;
 if(!engaged&&(std::abs(Dot(entry,mouth.right))>mouth.width+sideMargin||
               std::abs(Dot(entry,mouth.up))>verticalMargin))return FollowGate::Lateral;
 Vector3 tip{};
 if(aimAtOpening){
  auto direction=Subtract(mouth.center,probe.base);
  if(!Normalize(direction))return FollowGate::Reach;
  tip=Add(probe.base,Scale(direction,length));
 }else tip=ProjectToTipDepth(mouth,probe,mouth.center);
 if(Length(Subtract(tip,mouth.center))>(engaged?.09f:.065f))return FollowGate::Reach;
 offset=Subtract(tip,probe.tip);
 return FollowGate::Accepted;
}

inline FollowGate FollowPoint(const Probe& probe,Vector3 center,bool engaged){
 if(!Finite(center)||!Finite(probe.base)||!Finite(probe.tip))return FollowGate::Invalid;
 const float distance=Length(Subtract(center,probe.tip));
 if(!std::isfinite(distance))return FollowGate::Invalid;
 if(distance>(engaged?.09f:.055f))return FollowGate::Distance;
 const auto shaft=Subtract(probe.tip,probe.base);
 const auto direction=Subtract(center,probe.base);
 const float radius=Length(shaft),reach=Length(direction);
 if(!std::isfinite(radius)||!std::isfinite(reach)||radius<.015f||reach<.015f||
    std::abs(radius-reach)>(engaged?.055f:.03f)||
    Dot(shaft,direction)<.5f*radius*reach)return FollowGate::Reach;
 return FollowGate::Accepted;
}

// Test the actual rendered segment against the adjusted entrance, excluding the attraction margin.
inline bool CrossesPelvicAnchor(const Probe& probe,Vector3 anchor){
 auto axis=Subtract(probe.tip,probe.base);
 const float length=Length(axis);
 if(!Normalize(axis)||!Finite(anchor))return false;
 const auto offset=Subtract(anchor,probe.base);
 const float along=Dot(offset,axis);
 return along>=0.f&&length-along>=.003f&&Length(Subtract(offset,Scale(axis,along)))<=.008f;
}

struct PelvicApproach {
 FollowGate gate=FollowGate::Invalid;
 float reach=0,length=0;
 PoseMath::Quaternion rotation{};
};

inline PelvicApproach FollowPelvis(const Probe& probe,Vector3 center){
 auto axis=Subtract(probe.tip,probe.base);
 auto offset=Subtract(center,probe.base);
 const float length=Length(axis);
 const float reach=Length(offset);
 if(!std::isfinite(reach)||length<.015f||!Normalize(axis))return {};
 constexpr float attachmentReachMultiplier=1.3f;
 if(reach>length*attachmentReachMultiplier+1e-5f)return {FollowGate::Reach,reach,length};
 if(!Normalize(offset))return {FollowGate::Accepted,reach,length};
 auto perpendicular=Cross(axis,offset);
 const float sine=Length(perpendicular),cosine=Dot(axis,offset);
 if(sine<1e-6f){
  if(cosine>=0)return {FollowGate::Accepted,reach,length};
  perpendicular=Cross(axis,std::abs(axis.x)<.8f?Vector3{1,0,0}:Vector3{0,1,0});
  Normalize(perpendicular);
  return {FollowGate::Accepted,reach,length,{perpendicular.x,perpendicular.y,perpendicular.z,0}};
 }
 const float half=std::atan2(sine,cosine)*.5f;
 perpendicular=Scale(perpendicular,std::sin(half)/sine);
 return {FollowGate::Accepted,reach,length,{perpendicular.x,perpendicular.y,perpendicular.z,std::cos(half)}};
}

inline Vector3 PalmAnchor(Vector3 wrist,Vector3 middle){
 return Add(wrist,Scale(Subtract(middle,wrist),.55f));
}

inline bool PalmAxes(Vector3 wrist,Vector3 middle,Vector3 index,Vector3 little,bool left,AttachmentAxes& axes){
 auto up=Subtract(middle,wrist);
 if(!Normalize(up))return false;
 auto side=Subtract(little,index);
 if(!Normalize(side))return false;
 auto forward=Cross(side,up);
 if(!Normalize(forward))return false;
 if(!left)forward=Scale(forward,-1);
 axes={Cross(up,forward),up,forward};
 return true;
}

inline bool EnterRootContact(float distance,bool& touching){
 constexpr float enterDistance=.032f,releaseDistance=.042f;
 const bool wasTouching=touching;
 touching=std::isfinite(distance)&&distance>=0&&distance<=(wasTouching?releaseDistance:enterDistance);
 return touching&&!wasTouching;
}

inline float RootSurfaceDistance(const Probe& probe,Vector3 anchor){
 // Approximate the exposed root region with the first part of the current axis.
 const auto rootSection=Scale(Subtract(probe.tip,probe.base),.35f);
 const auto offset=Subtract(anchor,probe.base);
 const float lengthSquared=Dot(rootSection,rootSection);
 if(lengthSquared<=1e-8f)return Length(offset);
 const float along=std::clamp(Dot(offset,rootSection)/lengthSquared,0.f,1.f);
 return Length(Subtract(offset,Scale(rootSection,along)));
}

inline bool PelvicAnchor(Vector3 left,Vector3 right,Vector3 spine,Vector3 bodyForward,Vector3& anchor,AttachmentAxes* axes=nullptr){
 auto across=Subtract(right,left);
 const float width=Length(across);
 const auto hips=Scale(Add(left,right),.5f);
 if(!Normalize(across))return false;
 auto up=Subtract(spine,hips);
 up=Subtract(up,Scale(across,Dot(up,across)));
 if(!Normalize(up))return false;
 auto forward=Cross(across,up);
 if(Dot(forward,bodyForward)<0)forward=Scale(forward,-1);
 if(axes)*axes={Cross(up,forward),up,forward};
 anchor=Add(hips,Scale(Subtract(Scale(forward,.27f),Scale(up,.24f)),width));
 return Finite(anchor);
}

// Compute cleavage center & chest axes from left/right breast bones (or clavicles), chest spine, and head.
inline bool ChestAnchor(Vector3 leftBreast,Vector3 rightBreast,Vector3 chestParent,Vector3 head,
                        Vector3 bodyForward,Vector3& anchor,AttachmentAxes* axes=nullptr){
 if(!Finite(leftBreast)||!Finite(rightBreast)||!Finite(chestParent)||!Finite(head)||!Finite(bodyForward))return false;
 const auto mid=Scale(Add(leftBreast,rightBreast),.5f);
 auto up=Subtract(head,chestParent);
 if(!Normalize(up))return false;
 auto across=Subtract(rightBreast,leftBreast);
 across=Subtract(across,Scale(up,Dot(across,up)));
 if(!Normalize(across)){
  across=Cross(up,bodyForward);
  if(!Normalize(across))return false;
 }
 auto forward=Cross(across,up);
 if(!Normalize(forward))return false;
 if(Dot(forward,bodyForward)<0){
  forward=Scale(forward,-1.f);
  across=Scale(across,-1.f);
 }
 auto right=Cross(up,forward);
 if(!Normalize(right))return false;
 if(axes)*axes={right,up,forward};
 // Breast bone joints sit near the ribcage wall; push ~4.5 cm forward into the cleavage valley.
 anchor=Add(mid,Scale(forward,.045f));
 return Finite(anchor);
}

struct ChestContactSample {
 bool active=false;
 float radialDistance=1e9f;
 float along=0.f;
 float length=0.f;
 float engagement=0.f;
 Vector3 closestPoint{};
};

inline ChestContactSample MeasureChestContact(const Probe& probe,Vector3 anchor,bool engaged){
 ChestContactSample out{};
 auto axis=Subtract(probe.tip,probe.base);
 const float len=Length(axis);
 if(!Finite(anchor)||!std::isfinite(len)||len<.015f||!Normalize(axis))return out;
 const auto offset=Subtract(anchor,probe.base);
 const float along=std::clamp(Dot(offset,axis),0.f,len);
 const auto closest=Add(probe.base,Scale(axis,along));
 const float radial=Length(Subtract(anchor,closest));
 out.radialDistance=radial;
 out.along=along;
 out.length=len;
 out.closestPoint=closest;
 const float threshold=engaged?.095f:.072f;
 out.active=std::isfinite(radial)&&radial<=threshold&&along>=.004f;
 // Smoothly ramp squeeze/friction engagement as the shaft enters the cleavage zone (0..1).
 out.engagement=std::clamp(1.f-(radial-.022f)/.105f,0.f,1.f);
 if(along<.004f)out.engagement*=std::clamp(along/.004f,0.f,1.f);
 return out;
}

struct FootSoleFrame {
 Vector3 heel{};
 Vector3 toe{};
 Vector3 center{};
 AttachmentAxes axes{};
};

// Compute plantar sole frame & local axes for one foot.
// Uses Bip001_Foot world rotation when available (Endfield Biped convention: -X = sole outward/down, +Y = heel->toe, +Z = right),
// anchored at Toe0's outsole depth so both flat shoes and high heels start flush under the shoe sole instead of tilted along the shin.
inline bool ComputeFootSoleFrame(Vector3 footPos,Vector3 toePos,bool hasCalf,Vector3 calfPos,
                                 bool hasFootRot,PoseMath::Quaternion footWorldRot,
                                 FootSoleFrame& out){
 if(!Finite(footPos)||!Finite(toePos))return false;
 if(hasFootRot&&PoseMath::Normalize(footWorldRot)){
  Vector3 soleOut=PoseMath::Rotate(footWorldRot,{-1.f,0.f,0.f});
  Vector3 up     =PoseMath::Rotate(footWorldRot,{ 0.f,1.f,0.f});
  Vector3 right  =PoseMath::Rotate(footWorldRot,{ 0.f,0.f,1.f});
  if(Normalize(soleOut)&&Normalize(up)&&Normalize(right)){
   const Vector3 rel=Subtract(toePos,footPos);
   const float dSole=Dot(rel,soleOut);
   const float dFwd =Dot(rel,up);
   if(dSole>0.01f&&dFwd>0.005f){
    right=Cross(up,soleOut);
    if(Normalize(right)){
     soleOut=Cross(right,up);
     if(Normalize(soleOut)){
      const Vector3 soleOrigin=Add(footPos,Scale(soleOut,dSole));
      out.heel=Add(soleOrigin,Scale(up,-0.035f));
      out.toe =Add(soleOrigin,Scale(up,dFwd+0.065f));
      out.center=PoseMath::Lerp(out.heel,out.toe,0.5f);
      out.axes={right,up,soleOut};
      return Finite(out.center)&&Finite(out.heel)&&Finite(out.toe);
     }
    }
   }
  }
 }
 auto up=Subtract(toePos,footPos);
 if(!Normalize(up))return false;
 Vector3 soleOut{};
 bool hasNormal=false;
 if(hasCalf&&Finite(calfPos)){
  auto shin=Subtract(calfPos,footPos);
  shin=Subtract(shin,Scale(up,Dot(shin,up)));
  if(Normalize(shin)){
   soleOut=Scale(shin,-1.f);
   hasNormal=true;
  }
 }
 if(!hasNormal){
  Vector3 ref{0.f,1.f,0.f};
  if(std::abs(Dot(up,ref))>0.9f)ref={0.f,0.f,1.f};
  auto perp=Subtract(ref,Scale(up,Dot(ref,up)));
  if(!Normalize(perp))return false;
  soleOut=Scale(perp,-1.f);
 }
 auto right=Cross(up,soleOut);
 if(!Normalize(right))return false;
 soleOut=Cross(right,up);
 if(!Normalize(soleOut))return false;
 out.heel=footPos;
 out.toe=toePos;
 out.center=PoseMath::Lerp(footPos,toePos,0.55f);
 out.axes={right,up,soleOut};
 return Finite(out.center);
}

// Compute plantar sole center & local axes for one foot.
// axes.up = heel->toe, axes.forward = sole outward (downward from foot), axes.right = lateral.
inline bool FootSoleAnchor(Vector3 footPos,Vector3 toePos,bool hasCalf,Vector3 calfPos,
                           Vector3& soleCenter,AttachmentAxes* axes=nullptr,
                           bool hasFootRot=false,PoseMath::Quaternion footWorldRot={}){
 FootSoleFrame frame{};
 if(!ComputeFootSoleFrame(footPos,toePos,hasCalf,calfPos,hasFootRot,footWorldRot,frame))return false;
 soleCenter=Add(frame.center,Scale(frame.axes.forward,0.018f));
 if(axes)*axes=frame.axes;
 return Finite(soleCenter);
}

// Automatically resolve double-foot clamp channel or nearest single foot sole.
// footMode: 0 = auto (double when soles <= 20 cm apart AND facing each other), 1 = force single sole plane, 2 = force double-foot channel.
// outActiveSide: 0 = double foot, -1 = left foot, +1 = right foot.
struct FootGeometry {
 bool valid=false;
 bool isDouble=false;
 int activeSide=0; // 0 = double, -1 = left, +1 = right
 Vector3 anchor{}; // Preview/contact center (already offset & clearance-adjusted for single sole)
 Vector3 boneMid{}; // Un-cleared bone center (offset applied) for plane distance math
 Vector3 heel{}; // Heel endpoint (offset applied)
 Vector3 toe{}; // Toe endpoint (offset applied)
 AttachmentAxes axes{};
 AttachmentAxes axesL{},axesR{};
 bool hasL=false,hasR=false;
 float solePairDist=1e9f;
};

inline void ApplyFootPlaneRotation(AttachmentAxes& axes,Vector3& heel,Vector3& toe,Vector3 pivot,
                                   const std::array<float,3>& rotDeg){
 constexpr float degToRad=0.017453292519943295f;
 const float pitch=std::isfinite(rotDeg[0])?std::clamp(rotDeg[0],-180.f,180.f)*degToRad:0.f;
 const float roll =std::isfinite(rotDeg[1])?std::clamp(rotDeg[1],-180.f,180.f)*degToRad:0.f;
 const float yaw  =std::isfinite(rotDeg[2])?std::clamp(rotDeg[2],-180.f,180.f)*degToRad:0.f;
 if(std::abs(pitch)<1e-5f&&std::abs(roll)<1e-5f&&std::abs(yaw)<1e-5f)return;
 auto rotAxis=[](Vector3 axis,float rad)->PoseMath::Quaternion{
  const float half=rad*0.5f,s=std::sin(half);
  return {axis.x*s,axis.y*s,axis.z*s,std::cos(half)};
 };
 PoseMath::Quaternion q{};
 if(std::abs(pitch)>=1e-5f)q=PoseMath::Multiply(rotAxis(axes.right,pitch),q);
 const Vector3 up1=PoseMath::Rotate(q,axes.up);
 if(std::abs(roll)>=1e-5f)q=PoseMath::Multiply(rotAxis(up1,roll),q);
 const Vector3 fwd2=PoseMath::Rotate(q,axes.forward);
 if(std::abs(yaw)>=1e-5f)q=PoseMath::Multiply(rotAxis(fwd2,yaw),q);
 if(!PoseMath::Normalize(q))return;
 axes.right=PoseMath::Rotate(q,axes.right);
 axes.up=PoseMath::Rotate(q,axes.up);
 axes.forward=PoseMath::Rotate(q,axes.forward);
 Normalize(axes.right);Normalize(axes.up);Normalize(axes.forward);
 heel=Add(pivot,PoseMath::Rotate(q,Subtract(heel,pivot)));
 toe=Add(pivot,PoseMath::Rotate(q,Subtract(toe,pivot)));
}

inline bool BuildFootGeometry(bool hasL,Vector3 footL,Vector3 toeL,bool hasCalfL,Vector3 calfL,
                              bool hasR,Vector3 footR,Vector3 toeR,bool hasCalfR,Vector3 calfR,
                              bool hasProbeMid,Vector3 probeMid,int prevSide,int footMode,
                              const AttachmentOffset& offsetCm,float clearanceMeters,
                              FootGeometry& out,const std::array<float,3>& rotDeg={0.f,0.f,0.f},
                              bool hasRotL=false,PoseMath::Quaternion rotL={},
                              bool hasRotR=false,PoseMath::Quaternion rotR={},
                              const AttachmentOffset& doubleOffsetCm={0.f,0.f,0.f}){
 out=FootGeometry{};
 FootSoleFrame frameL{},frameR{};
 const bool okL=hasL&&ComputeFootSoleFrame(footL,toeL,hasCalfL,calfL,hasRotL,rotL,frameL);
 const bool okR=hasR&&ComputeFootSoleFrame(footR,toeR,hasCalfR,calfR,hasRotR,rotR,frameR);
 out.hasL=okL;out.hasR=okR;out.axesL=frameL.axes;out.axesR=frameR.axes;
 if(!okL&&!okR)return false;
 const Vector3 soleL=Add(frameL.center,Scale(frameL.axes.forward,0.018f));
 const Vector3 soleR=Add(frameR.center,Scale(frameR.axes.forward,0.018f));
 const AttachmentAxes axesL=frameL.axes,axesR=frameR.axes;
 const float clearM=std::clamp(std::isfinite(clearanceMeters)?clearanceMeters:0.042f,
                               FootClearanceMinCm*0.01f,FootClearanceMaxCm*0.01f);
 bool useDouble=false;
 if(okL&&okR){
  out.solePairDist=Length(Subtract(frameR.center,frameL.center));
  const float doubleThreshold=(prevSide==0)?0.23f:0.20f;
  if(footMode==2)useDouble=true;
  else if(footMode==1)useDouble=false;
  else useDouble=(out.solePairDist<=doubleThreshold);
 }
 if(useDouble){
  auto heelMid=PoseMath::Lerp(frameL.heel,frameR.heel,0.5f);
  auto toeMid=PoseMath::Lerp(frameL.toe,frameR.toe,0.5f);
  auto mid=PoseMath::Lerp(frameL.center,frameR.center,0.5f);
  auto up=Subtract(toeMid,heelMid);
  if(!Normalize(up)){
   up=Add(axesL.up,axesR.up);
   if(!Normalize(up))up=axesR.up;
  }
  auto across=Subtract(soleR,soleL);
  across=Subtract(across,Scale(up,Dot(across,up)));
  if(!Normalize(across)){
   across=Add(axesL.right,axesR.right);
   across=Subtract(across,Scale(up,Dot(across,up)));
   if(!Normalize(across))across=axesR.right;
  }
  auto forward=Cross(across,up);
  if(!Normalize(forward))forward=axesR.forward;
  const auto soleSum=Add(axesL.forward,axesR.forward);
  if(Length(soleSum)>0.1f&&Dot(forward,soleSum)<0.f){
   forward=Scale(forward,-1.f);
   across=Scale(across,-1.f);
  }
  auto right=Cross(up,forward);
  if(!Normalize(right))right=across;
  out.axes={right,up,forward};
  // Double-foot mode uses its own dedicated arch-center offset (independent from single-foot offset & sole-plane rotation).
  const Vector3 offVec=Subtract(OffsetAnchor({0,0,0},out.axes,doubleOffsetCm),{0,0,0});
  out.heel=Add(heelMid,offVec);
  out.toe=Add(toeMid,offVec);
  out.boneMid=Add(mid,offVec);
  out.anchor=out.boneMid;
  out.isDouble=true;
  out.activeSide=0;
  out.valid=Finite(out.anchor)&&Finite(out.heel)&&Finite(out.toe);
  return out.valid;
 }
 bool pickRight=okR;
 if(okL&&okR){
  if(hasProbeMid&&Finite(probeMid)){
   const float dL=Length(Subtract(probeMid,Add(frameL.center,Scale(axesL.forward,clearM))));
   const float dR=Length(Subtract(probeMid,Add(frameR.center,Scale(axesR.forward,clearM))));
   const float bias=(prevSide==-1)?0.025f:(prevSide==1?-0.025f:0.f);
   pickRight=(dR+bias)<dL;
  }else if(prevSide==-1){
   pickRight=false;
  }
 }
 const FootSoleFrame& picked=pickRight?frameR:frameL;
 out.axes=picked.axes;
 const Vector3 offVec=Subtract(OffsetAnchor({0,0,0},picked.axes,offsetCm),{0,0,0});
 out.heel=Add(picked.heel,offVec);
 out.toe=Add(picked.toe,offVec);
 out.boneMid=Add(picked.center,offVec);
 ApplyFootPlaneRotation(out.axes,out.heel,out.toe,out.boneMid,rotDeg);
 // Place surface anchor clearanceMeters outward along rotated sole normal (+out.axes.forward) from sole center.
 out.anchor=Add(out.boneMid,Scale(out.axes.forward,clearM));
 out.isDouble=false;
 out.activeSide=pickRight?1:-1;
 out.valid=Finite(out.anchor)&&Finite(out.heel)&&Finite(out.toe);
 return out.valid;
}

inline bool FootAnchor(bool hasL,Vector3 footL,Vector3 toeL,bool hasCalfL,Vector3 calfL,
                       bool hasR,Vector3 footR,Vector3 toeR,bool hasCalfR,Vector3 calfR,
                       bool hasProbeMid,Vector3 probeMid,int prevSide,
                       Vector3& anchor,AttachmentAxes* axes=nullptr,
                       bool* outIsDouble=nullptr,int* outActiveSide=nullptr,
                       AttachmentAxes* outAxesL=nullptr,AttachmentAxes* outAxesR=nullptr,
                       int footMode=0,float clearanceMeters=0.042f){
 FootGeometry geom{};
 if(!BuildFootGeometry(hasL,footL,toeL,hasCalfL,calfL,hasR,footR,toeR,hasCalfR,calfR,
                       hasProbeMid,probeMid,prevSide,footMode,AttachmentOffset{},clearanceMeters,geom))return false;
 anchor=geom.anchor;
 if(axes)*axes=geom.axes;
 if(outIsDouble)*outIsDouble=geom.isDouble;
 if(outActiveSide)*outActiveSide=geom.activeSide;
 if(outAxesL&&geom.hasL)*outAxesL=geom.axesL;
 if(outAxesR&&geom.hasR)*outAxesR=geom.axesR;
 return true;
}

struct FootAimResult {
 bool engaged=false;
 bool penetrating=false;
 Vector3 worldAimDirection{}; // Desired shaft direction (base -> desiredTip)
 Vector3 contactPoint{}; // Representative contact point on sole/channel
 float ankleSpreadRad=0.f; // Optional outward ankle roll in double-foot mode when soles are narrower than clearance
};

struct FootPlanePreview {
 bool valid=false;
 bool isDouble=false;
 bool activeAlert=false;
 struct Pt { float x=0.f,y=0.f; bool ok=false; };
 int quadCount=0;
 std::array<std::array<Pt,4>,2> quads{};
 int gridCount=0;
 std::array<std::array<Pt,2>,8> grids{};
 Pt center{},boneCenter{},arrowTip{},axisStart{},axisEnd{};
};

// Solve single-foot sole-plane anti-clipping (guarantees shaft tip stays >= clearance on sole side, bending tangent to sole)
// or double-foot arch-midpoint pass-through (aims shaft directly through the center point between both arches).
inline FootAimResult SolveFootContact(const Probe& probe,const FootGeometry& geom,bool wasEngaged,float clearanceMeters){
 FootAimResult res{};
 if(!geom.valid||!Finite(probe.base)||!Finite(probe.tip))return res;
 const Vector3 shaft=Subtract(probe.tip,probe.base);
 const float shaftLen=Length(shaft);
 if(!std::isfinite(shaftLen)||shaftLen<0.015f)return res;
 const Vector3 shaftDir=Scale(shaft,1.f/shaftLen);
 const float clearM=std::clamp(std::isfinite(clearanceMeters)?clearanceMeters:0.042f,
                               FootClearanceMinCm*0.01f,FootClearanceMaxCm*0.01f);

 // Closest point on the [heel, toe] segment to the shaft midpoint (used for single-foot proximity gating).
 const Vector3 segVec=Subtract(geom.toe,geom.heel);
 const float segLen=Length(segVec);
 const Vector3 segDir=segLen>1e-4f?Scale(segVec,1.f/segLen):geom.axes.up;
 const Vector3 probeMid=PoseMath::Lerp(probe.base,probe.tip,0.55f);

 if(geom.isDouble){
  // Double-foot pass-through: aim the shaft directly through the midpoint between both arches (geom.anchor)
  // so whether both feet are side-by-side or soles-together, the shaft threads cleanly through the center arch gap.
  const Vector3 archMid=geom.anchor;
  const Vector3 toArch=Subtract(archMid,probe.base);
  const float reach=Length(toArch);
  if(!std::isfinite(reach))return res;
  const float along=std::clamp(Dot(toArch,shaftDir),0.f,shaftLen);
  const Vector3 closestOnShaft=Add(probe.base,Scale(shaftDir,along));
  const float distToShaft=Length(Subtract(archMid,closestOnShaft));
  const float maxDist=wasEngaged?0.18f:0.14f;
  const float maxReach=shaftLen*(wasEngaged?1.55f:1.35f)+0.04f;
  if(distToShaft>maxDist||reach>maxReach)return res;
  Vector3 aimDir=shaftDir;
  if(reach>=0.020f){
   aimDir=Scale(toArch,1.f/reach);
  }
  // Reject extreme backwards flips (> ~78 deg from natural shaft orientation).
  if(Dot(aimDir,shaftDir)<0.20f)return res;
  res.engaged=true;
  res.worldAimDirection=aimDir;
  res.contactPoint=archMid;
  // If soles are pinched closer together than 1.45 * clearance, gently roll ankles outward up to ~12 deg to open a cradle.
  const float desiredGap=std::max(0.02f,clearM*1.45f);
  if(geom.solePairDist<desiredGap&&desiredGap>0.01f){
   const float deficit=std::clamp((desiredGap-geom.solePairDist)/desiredGap,0.f,1.f);
   res.ankleSpreadRad=deficit*0.21f;
  }
  return res;
 }

 // Single-foot sole-plane anti-clipping:
 // Treat sole plane at (geom.boneMid + normal * clearM) as an impenetrable barrier.
 const Vector3 normal=geom.axes.forward;
 const float tFoot=std::clamp(Dot(Subtract(probeMid,geom.heel),segDir),-0.05f,segLen+0.07f);
 const Vector3 footSegPt=Add(geom.heel,Scale(segDir,tFoot));
 const Vector3 surfPt=Add(footSegPt,Scale(normal,clearM));
 const float across=std::abs(Dot(Subtract(probeMid,footSegPt),geom.axes.right));
 const float tipSigned=Dot(Subtract(probe.tip,geom.boneMid),normal);
 const float baseSigned=Dot(Subtract(probe.base,geom.boneMid),normal);
 const float midSigned=Dot(Subtract(probeMid,geom.boneMid),normal);
 const float maxAcross=wasEngaged?0.135f:0.105f;
 const float maxAbove=clearM+(wasEngaged?0.11f:0.075f);
 const float minBelow=clearM-0.14f;
 if(across>maxAcross||midSigned>maxAbove||midSigned<minBelow)return res;

 res.contactPoint=surfPt;
 // Exact sphere-plane projection: keep rotated tip at exact distance shaftLen from base AND at signedDist == clearM.
 const float targetSigned=(tipSigned<clearM)?clearM:std::min(tipSigned,clearM+0.012f);
 const float d=targetSigned-baseSigned;
 if(std::abs(d)>=shaftLen*0.98f){
  // Base is too far perpendicular to the sole plane to lie tangent; simply aim gently toward the sole surface point.
  Vector3 aimDir=Subtract(surfPt,probe.base);
  if(!Normalize(aimDir)||Dot(aimDir,shaftDir)<0.25f)return res;
  res.engaged=true;
  res.penetrating=tipSigned<clearM;
  res.worldAimDirection=aimDir;
  return res;
 }
 // Project original shaft direction onto the sole plane, softly guiding toward foot centerline without piercing.
 Vector3 tangent=Subtract(shaftDir,Scale(normal,Dot(shaftDir,normal)));
 Vector3 toCenter=Subtract(surfPt,probe.base);
 toCenter=Subtract(toCenter,Scale(normal,Dot(toCenter,normal)));
 if(Normalize(toCenter)){
  if(Normalize(tangent)){
   tangent=Add(Scale(tangent,0.72f),Scale(toCenter,0.28f));
  }else{
   tangent=toCenter;
  }
 }
 if(!Normalize(tangent))tangent=segDir;
 const float horiz=std::sqrt(std::max(0.f,shaftLen*shaftLen-d*d));
 Vector3 exactVec=Add(Scale(normal,d),Scale(tangent,horiz));
 if(!Normalize(exactVec)||Dot(exactVec,shaftDir)<0.15f)return res;
 res.engaged=true;
 res.penetrating=tipSigned<clearM;
 res.worldAimDirection=exactVec;
 return res;
}

// Compute armpit pocket anchor & chest-aligned axes, auto-selecting left (-1) or right (+1) side closest to shaft.
inline bool ArmpitAnchor(Vector3 leftUpperArm,Vector3 rightUpperArm,Vector3 spineUpper,Vector3 head,
                         Vector3 bodyForward,bool hasProbeMid,Vector3 probeMid,int prevSide,
                         Vector3& anchor,AttachmentAxes* axes=nullptr,int* outSide=nullptr){
 if(!Finite(leftUpperArm)||!Finite(rightUpperArm)||!Finite(spineUpper)||!Finite(head)||!Finite(bodyForward))return false;
 auto up=Subtract(head,spineUpper);
 if(!Normalize(up))return false;
 auto across=Subtract(rightUpperArm,leftUpperArm);
 across=Subtract(across,Scale(up,Dot(across,up)));
 if(!Normalize(across)){
  across=Cross(up,bodyForward);
  if(!Normalize(across))return false;
 }
 auto forward=Cross(across,up);
 if(!Normalize(forward))return false;
 if(Dot(forward,bodyForward)<0.f){
  forward=Scale(forward,-1.f);
  across=Scale(across,-1.f);
 }
 auto right=Cross(up,forward);
 if(!Normalize(right))return false;
 // Axillary hollow lies ~78% from upper spine toward shoulder joint, 5 cm down and 2 cm forward into the arm-chest crease.
 const auto pocket=[&](Vector3 shoulder){
  auto p=PoseMath::Lerp(spineUpper,shoulder,0.78f);
  p=Add(p,Scale(up,-0.050f));
  p=Add(p,Scale(forward,0.020f));
  return p;
 };
 const Vector3 pocketL=pocket(leftUpperArm);
 const Vector3 pocketR=pocket(rightUpperArm);
 bool pickRight=true;
 if(hasProbeMid&&Finite(probeMid)){
  const float dL=Length(Subtract(probeMid,pocketL));
  const float dR=Length(Subtract(probeMid,pocketR));
  const float bias=(prevSide==-1)?0.030f:(prevSide==1?-0.030f:0.f);
  pickRight=(dR+bias)<dL;
 }else if(prevSide==-1){
  pickRight=false;
 }
 anchor=pickRight?pocketR:pocketL;
 if(axes)*axes={right,up,forward};
 if(outSide)*outSide=pickRight?1:-1;
 return Finite(anchor);
}

inline PoseMath::Quaternion AimRotation(Vector3 original,Vector3 aim,float maxAngleRad=1.04719755f){
 if(!Normalize(original)||!Normalize(aim))return {};
 auto axis=Cross(original,aim);
 const float sine=Length(axis),cosine=std::clamp(Dot(original,aim),-1.f,1.f);
 if(sine<.0001f)return {};
 axis=Scale(axis,1/sine);
 const float half=std::min(std::atan2(sine,cosine),maxAngleRad)*.5f;
 return {axis.x*std::sin(half),axis.y*std::sin(half),axis.z*std::sin(half),std::cos(half)};
}

inline Vector3 RotateAround(Vector3 pivot,PoseMath::Quaternion rotation,Vector3 point){
 return Add(pivot,PoseMath::Rotate(rotation,Subtract(point,pivot)));
}

inline float RootRotationWeight(float rootToTip,float ryuSpanMeters=0){
 // Keep Ryu's first 5 mm fixed at the seam, regardless of its mesh length.
 const float fixedEnd=ryuSpanMeters>0?.005f/ryuSpanMeters:.20f;
 const float rigidStart=fixedEnd+(ryuSpanMeters>0?.20f:.22f);
 const auto t=std::clamp((rootToTip-fixedEnd)/(rigidStart-fixedEnd),0.f,1.f);
 return t*t*(3-2*t);
}

inline Vector3 RotateAttachedVertex(Vector3 pivot,PoseMath::Quaternion rotation,Vector3 point,float weight){
 if(weight<=0)return point;
 if(weight<1)rotation=PoseMath::Nlerp({},rotation,weight);
 return RotateAround(pivot,rotation,point);
}

inline bool ToLocalDelta(Vector3 x,Vector3 y,Vector3 z,Vector3 world,Vector3& local){
 const float determinant=Dot(x,Cross(y,z));
 if(!Finite(world)||!std::isfinite(determinant)||std::abs(determinant)<.00001f)return false;
 local={Dot(world,Cross(y,z))/determinant,Dot(world,Cross(z,x))/determinant,
        Dot(world,Cross(x,y))/determinant};
 return Finite(local);
}

inline bool TriangleOverlapsBox(const std::array<Vector3,3>& triangle,Vector3 half){
 const auto separated=[&](Vector3 axis){
  const float reach=std::abs(axis.x)*half.x+std::abs(axis.y)*half.y+std::abs(axis.z)*half.z;
  const auto a=Dot(triangle[0],axis),b=Dot(triangle[1],axis),c=Dot(triangle[2],axis);
  return std::min({a,b,c})>reach||std::max({a,b,c})<-reach;
 };
 constexpr std::array<Vector3,3> axes{{{1,0,0},{0,1,0},{0,0,1}}};
 for(auto axis:axes)if(separated(axis))return false;
 const auto e0=Subtract(triangle[1],triangle[0]),e1=Subtract(triangle[2],triangle[1]);
 if(separated(Cross(e0,e1)))return false;
 for(auto edge:{e0,e1,Subtract(triangle[0],triangle[2])})
  for(auto axis:axes)if(separated(Cross(edge,axis)))return false;
 return true;
}

// Surface intersection handles first contact. Parity handles a box fully
// enclosed by the closed mesh after entry.
inline bool LipBoxContact(const std::vector<Vector3>& points,const std::vector<size_t>& indices,
                          Vector3 half,std::vector<float>& rayHits,float centerZ=0){
 rayHits.clear();
 for(size_t i=0;i+2<indices.size();i+=3){
  auto triangle=std::array{points[indices[i]],points[indices[i+1]],points[indices[i+2]]};
  for(auto& corner:triangle)corner.z-=centerZ;
  if(TriangleOverlapsBox(triangle,half))return true;
  const auto a=triangle[0],u=Subtract(triangle[1],a),v=Subtract(triangle[2],a);
  const auto det=u.x*v.y-u.y*v.x;
  if(std::abs(det)<1e-9f)continue;
  constexpr float rayX=.000137f,rayY=.000211f;
  const auto x=rayX-a.x,y=rayY-a.y;
  const auto b=(x*v.y-y*v.x)/det,c=(u.x*y-u.y*x)/det;
  if(b<0||c<0||b+c>1)continue;
  const auto distance=a.z+b*u.z+c*v.z;
  if(std::abs(distance)>1e-6f&&std::isfinite(distance))rayHits.push_back(distance);
 }
 std::sort(rayHits.begin(),rayHits.end());
 size_t front=0,back=0;
 float previous=0;
 for(auto z:rayHits){
  if((z<0)==(previous<0)&&std::abs(z-previous)<.00001f&&previous!=0)continue;
  if(z>0)++front;
  else ++back;
  previous=z;
 }
 return front%2!=0&&back%2!=0;
}

inline bool LipInsertionContact(const std::vector<Vector3>& points,const std::vector<size_t>& indices,
                                const Probe& probe,Vector3 half,std::vector<float>& rayHits){
 // The outward axis is positive. Check a separate slab just inside the lips.
 return probe.base.z>=-.0015f&&probe.base.z-probe.tip.z>.002f&&
        LipBoxContact(points,indices,half,rayHits,-.0035f);
}

inline bool RetainLipContact(const std::vector<Vector3>& points,const std::vector<size_t>& indices,
                             const Entrance& entrance,Vector3 half,bool entered,std::vector<float>& rayHits,
                             float currentOpening=0){
 if(entered){
  // Keep the original outer edge and expand vertically to match the currently open mouth aperture.
  const float openHalfY=std::max(half.y+.004f,std::max(0.f,currentOpening)*.75f+.004f);
  const Vector3 aperture{std::max(entrance.width,half.x+.004f),openHalfY,half.z+.0045f};
  return LipBoxContact(points,indices,aperture,rayHits,-.0015f);
 }
 return LipBoxContact(points,indices,Add(half,{.002f,.002f,.003f}),rayHits);
}

// Measure across the shaft at the mouth position. An oblique lip plane can
// cut along the length of the mesh and is unsuitable for measuring thickness.
inline float ShaftThickness(const std::vector<Vector3>& points,const std::vector<size_t>& indices,
                            const Probe& probe,std::array<std::vector<float>,3>& hits){
 auto axis=Subtract(probe.tip,probe.base);
 const auto length=Length(axis);
 if(length<.004f||!Normalize(axis))return 0;
 auto up=Subtract(Vector3{0,1,0},Scale(axis,axis.y));
 if(!Normalize(up))return 0;
 const auto across=Cross(axis,up);
 const auto center=Add(probe.base,Scale(axis,std::clamp(-Dot(probe.base,axis),.001f,length-.001f)));
 const float mouthX=-Dot(center,across),mouthY=-Dot(center,up);
 const std::array<float,3> rays{mouthX,mouthX-.003f,mouthX+.003f};
 for(auto& ray:hits)ray.clear();
 for(size_t i=0;i+2<indices.size();i+=3){
  const std::array<Vector3,3> triangle{points[indices[i]],points[indices[i+1]],points[indices[i+2]]};
  const std::array<float,3> distances{Dot(Subtract(triangle[0],center),axis),
                                      Dot(Subtract(triangle[1],center),axis),
                                      Dot(Subtract(triangle[2],center),axis)};
  std::array<Vector3,2> section{};
  size_t count=0;
  for(size_t edge=0;edge<3;++edge){
   const auto next=(edge+1)%3;
   const auto a=distances[edge],b=distances[next];
   if((a<0)==(b<0))continue;
   section[count++]=Subtract(PoseMath::Lerp(triangle[edge],triangle[next],a/(a-b)),center);
  }
  if(count!=2)continue;
  const float x0=Dot(section[0],across),x1=Dot(section[1],across);
  for(size_t ray=0;ray<rays.size();++ray){
   const auto x=rays[ray];
   if((x0<x)==(x1<x))continue;
   const auto y=std::lerp(Dot(section[0],up),Dot(section[1],up),(x-x0)/(x1-x0));
   if(std::isfinite(y))hits[ray].push_back(y);
  }
 }
 float thickness=0;
 for(auto& ray:hits){
  std::sort(ray.begin(),ray.end());
  for(size_t i=0;i+1<ray.size();i+=2){
   const auto low=ray[i],high=ray[i+1];
   if(low<=mouthY+.0045f&&high>=mouthY-.0045f)thickness=std::max(thickness,high-low);
  }
 }
 return thickness;
}

inline float OpeningForThickness(float thickness){
 if(!std::isfinite(thickness)||thickness<=0)return 0;
 constexpr float knee=.018f;
 if(thickness<=knee)return thickness;
 return knee+knee*(1-std::exp(-(thickness-knee)/knee));
}

struct LipOpening {
 bool touching=false;
 float opening=0,requested=0,missingTime=0;

 bool HasEntered()const{return requested>0;}

 void Step(bool contact,bool retainedOverlap,bool inserted,float sample,float dt){
  const float elapsed=std::isfinite(dt)&&dt>0?std::min(dt,.05f):0.f;
  if(contact||(touching&&retainedOverlap)){
   missingTime=0;
   if(contact){
    touching=true;
    if(inserted||HasEntered()){
     if(sample>0&&std::isfinite(sample))requested=sample;
     else if(!HasEntered())requested=OpeningForThickness(.006f);
    }
   }
  }else if(touching){
   missingTime+=elapsed;
   if(missingTime>=.12f){
    requested=0;
    touching=false;
   }
  }
  const float release=touching?5.f:12.f;
  const float rate=requested>opening?20.f:release;
  opening+=(requested-opening)*(1-std::exp(-rate*elapsed));
 }
};

inline float JawAngle(float opening,float gap,float lever){
 if(!std::isfinite(opening)||!std::isfinite(gap)||!std::isfinite(lever))return 0;
 auto needed=std::max(0.f,opening-std::max(0.f,gap));
 return std::min(.42f,std::atan2(needed,std::clamp(lever,.07f,.13f)));
}
}
