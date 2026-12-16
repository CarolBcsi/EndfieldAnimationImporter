#pragma once
#include "pose_math.h"
#include "vr_math.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace BoneGizmo {

constexpr float kPi = 3.14159265358979323846f;

struct BoneLink {
 float x0 = 0.f, y0 = 0.f, x1 = 0.f, y1 = 0.f;
 float depth = 0.f;
 int actor = 0;
 bool selected = false;
 bool directChild = false;
 std::string parentKey;
 std::string parentName;
 std::string parentGroup;
};

struct BoneJoint {
 float x = 0.f, y = 0.f;
 float depth = 0.f;
 int actor = 0;
 bool selected = false;
 std::string key;
 std::string name;
 std::string group;
};

struct PickedBone {
 bool valid = false;
 bool isLink = false;
 int actor = 0;
 float x = 0.f, y = 0.f;
 float depth = 0.f;
 std::string key;
 std::string name;
 std::string group;
};

struct GizmoSegment {
 float x0 = 0.f, y0 = 0.f, x1 = 0.f, y1 = 0.f;
 float depth = 0.f;
 uint8_t axis = 0; // 0=X (red), 1=Y (green), 2=Z (blue)
 float alpha = 1.f;
 float width = 2.f;
 bool active = false;
};

struct GizmoArrow {
 float x0 = 0.f, y0 = 0.f, x1 = 0.f, y1 = 0.f;
 uint8_t axis = 0; // 0=X (red), 1=Y (green), 2=Z (blue)
 bool active = false;
 bool isScale = false;
 bool isAxle = false;
 // World-space length represented by the drawable arrow/bar; overview ticks are draggable too.
 float worldLength = 0.f;
 bool overviewTick = false;
};

// Projected unit basis of one rotation ring, in top-left normalized screen space relative to the ring
// center. +U is the ring point at angle 0, +V is the ring point at +90 degrees; dragging rotates +U toward +V.
struct RingBasis {
 bool valid = false;
 float ux = 0.f, uy = 0.f;
 float vx = 0.f, vy = 0.f;
};

struct PreviewFrame {
 bool valid = false;
 bool centerVisible = false;
 float centerX = 0.f, centerY = 0.f;
 int activeField = -1; // -1=overview, 0..2=pos XYZ, 3..5=rot XYZ, 6..8=scale XYZ
 std::string boneLabel;
 std::string boneKey;
 int boneActor = 0;
 float gizmoRadius = 0.f;
 std::array<RingBasis, 3> ringBasis{};
 std::vector<BoneLink> links;
 std::vector<BoneJoint> joints;
 std::vector<GizmoSegment> ringSegments;
 std::vector<GizmoArrow> axisArrows;
};

// Resolves the field selected by an axis hotkey. activeField is -1 (overview) or 0..8.
// Direct keys keep the active mode (position/rotation/scale); cycling advances the current axis.
// mode is the remembered mode used when activating from overview. outMode receives the new mode.
inline int GizmoAxisSelection(int activeField, int requestedAxis, int mode, bool cycle, int& outMode) {
 mode = std::clamp(mode, 0, 2);
 const bool fieldActive = activeField >= 0 && activeField <= 8;
 if (fieldActive) mode = activeField / 3;
 int axis = std::clamp(requestedAxis, 0, 2);
 if (cycle) axis = ((fieldActive ? activeField % 3 : axis) + 1) % 3;
 outMode = mode;
 return mode * 3 + axis;
}

// Resolves the field selected by a mode hotkey. activeField is -1 (overview) or 0..8.
// Direct keys select requestedMode (0 position, 1 rotation, 2 scale) and keep the
// active/remembered axis; cycling advances the current mode and keeps the axis.
// axis is the remembered axis used from overview; outAxis receives the new axis.
inline int GizmoModeSelection(int activeField, int requestedMode, int axis, bool cycle, int& outAxis) {
 requestedMode = std::clamp(requestedMode, 0, 2);
 axis = std::clamp(axis, 0, 2);
 const bool fieldActive = activeField >= 0 && activeField <= 8;
 if (fieldActive) axis = activeField % 3;
 int mode = requestedMode;
 if (cycle) mode = ((fieldActive ? activeField / 3 : mode) + 1) % 3;
 outAxis = axis;
 return mode * 3 + axis;
}

// Column-major Unity Matrix4x4 (m[col*4 + row]) projection to top-left normalized screen [0..1].
inline bool ProjectPoint(const EaiVr::UnityMatrix4x4& view,
                         const EaiVr::UnityMatrix4x4& proj,
                         const PoseMath::Vector3& worldPos,
                         float& outX,
                         float& outY,
                         float& outDepth) {
 if (!PoseMath::Finite(worldPos)) return false;
 const float vx = view.m[0] * worldPos.x + view.m[4] * worldPos.y + view.m[8] * worldPos.z + view.m[12];
 const float vy = view.m[1] * worldPos.x + view.m[5] * worldPos.y + view.m[9] * worldPos.z + view.m[13];
 const float vz = view.m[2] * worldPos.x + view.m[6] * worldPos.y + view.m[10] * worldPos.z + view.m[14];
 const float vw = view.m[3] * worldPos.x + view.m[7] * worldPos.y + view.m[11] * worldPos.z + view.m[15];
 const float depth = -vz;
 if (!std::isfinite(depth) || depth <= 0.02f || depth > 80.f) return false;

 const float cx = proj.m[0] * vx + proj.m[4] * vy + proj.m[8] * vz + proj.m[12] * vw;
 const float cy = proj.m[1] * vx + proj.m[5] * vy + proj.m[9] * vz + proj.m[13] * vw;
 const float cw = proj.m[3] * vx + proj.m[7] * vy + proj.m[11] * vz + proj.m[15] * vw;
 if (!std::isfinite(cw) || std::abs(cw) < 1e-5f || cw <= 0.f) return false;

 const float ndcX = cx / cw;
 const float ndcY = cy / cw;
 if (!std::isfinite(ndcX) || !std::isfinite(ndcY)) return false;
 outX = ndcX * 0.5f + 0.5f;
 outY = 0.5f - ndcY * 0.5f;
 outDepth = depth;
 return outX >= -0.35f && outX <= 1.35f && outY >= -0.35f && outY <= 1.35f;
}

inline std::string LowerAscii(std::string_view text) {
 std::string out(text);
 for (char& c : out) {
  if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
 }
 return out;
}

// Keep clean humanoid skeleton joints for MMD-style wireframe; exclude tiny face/hair/cloth clutter
// (the selected bone, its parent, and its direct children are always included regardless).
inline bool IsSkeletonDisplayBone(std::string_view boneName) {
 if (boneName.empty()) return false;
 const std::string lo = LowerAscii(boneName);
 if (lo == "@root" || lo == "root" || lo == "bip001") return true;
 // Always exclude technical/helper/twist/weapon/camera nodes first.
 if (lo.find("nub") != std::string::npos || lo.find("twist") != std::string::npos ||
     lo.find("helper") != std::string::npos || lo.find("collider") != std::string::npos ||
     lo.find("weapon") != std::string::npos || lo.find("camera") != std::string::npos) {
  return false;
 }
 if (!lo.starts_with("bip001")) return false;
 // Explicitly whitelist core humanoid Bip001 limbs, torso, head, and extremities first
 // so words like "forearm" (contains "ear") are never accidentally filtered out.
 if (lo.find("pelvis") != std::string::npos || lo.find("spine") != std::string::npos ||
     lo.find("neck") != std::string::npos || lo.find("head") != std::string::npos ||
     lo.find("clavicle") != std::string::npos || lo.find("upperarm") != std::string::npos ||
     lo.find("forearm") != std::string::npos || lo.find("hand") != std::string::npos ||
     lo.find("finger") != std::string::npos || lo.find("thigh") != std::string::npos ||
     lo.find("calf") != std::string::npos || lo.find("foot") != std::string::npos ||
     lo.find("toe") != std::string::npos) {
  // Exclude hair/face/ear/cloth attachments parented under Head/Spine/Pelvis (e.g. Bip001_Head_Hair01).
  if (lo.find("hair") != std::string::npos || lo.find("skirt") != std::string::npos ||
      lo.find("cloth") != std::string::npos || lo.find("ribbon") != std::string::npos ||
      lo.find("cape") != std::string::npos || lo.find("coat") != std::string::npos ||
      lo.find("eye") != std::string::npos || lo.find("lid") != std::string::npos ||
      lo.find("brow") != std::string::npos || lo.find("lip") != std::string::npos ||
      lo.find("mouth") != std::string::npos || lo.find("jaw") != std::string::npos ||
      lo.find("tongue") != std::string::npos || lo.find("teeth") != std::string::npos ||
      lo.find("cheek") != std::string::npos || lo.find("horn") != std::string::npos ||
      lo.find("tail") != std::string::npos) {
   return false;
  }
  if (lo.find("forearm") == std::string::npos && lo.find("ear") != std::string::npos) {
   return false;
  }
  return true;
 }
 return false;
}

inline PickedBone PickBoneAtScreenPoint(const PreviewFrame& frame,
                                        float normX,
                                        float normY,
                                        float jointRadiusNormX,
                                        float jointRadiusNormY,
                                        float linkRadiusNormX,
                                        float linkRadiusNormY) {
 PickedBone best{};
 if (!frame.valid || jointRadiusNormX <= 1e-6f || jointRadiusNormY <= 1e-6f) return best;

 // 1) Prefer joint dots within hit ellipse. Close ties prefer shallower camera depth.
 float bestScore = 1e9f;
 for (const auto& j : frame.joints) {
  if (j.key.empty()) continue;
  const float dx = (normX - j.x) / jointRadiusNormX;
  const float dy = (normY - j.y) / jointRadiusNormY;
  const float distSq = dx * dx + dy * dy;
  if (distSq > 1.0f) continue;
  const float dist = std::sqrt(distSq);
  const float score = dist + std::clamp(j.depth, 0.f, 20.f) * 0.025f;
  if (!best.valid || score < bestScore) {
   bestScore = score;
   best.valid = true;
   best.isLink = false;
   best.actor = j.actor;
   best.x = j.x;
   best.y = j.y;
   best.depth = j.depth;
   best.key = j.key;
   best.name = j.name;
   best.group = j.group;
  }
 }
 if (best.valid) return best;

 // 2) Fallback: clicking along a bone stick selects its parent bone.
 if (linkRadiusNormX <= 1e-6f || linkRadiusNormY <= 1e-6f) return best;
 bestScore = 1e9f;
 for (const auto& link : frame.links) {
  if (link.parentKey.empty()) continue;
  const float x0 = link.x0 / linkRadiusNormX, y0 = link.y0 / linkRadiusNormY;
  const float x1 = link.x1 / linkRadiusNormX, y1 = link.y1 / linkRadiusNormY;
  const float px = normX / linkRadiusNormX, py = normY / linkRadiusNormY;
  const float vx = x1 - x0, vy = y1 - y0;
  const float lenSq = vx * vx + vy * vy;
  if (lenSq < 1e-4f) continue;
  const float t = std::clamp(((px - x0) * vx + (py - y0) * vy) / lenSq, 0.f, 1.f);
  const float dx = (px - x0) - vx * t;
  const float dy = (py - y0) - vy * t;
  const float distSq = dx * dx + dy * dy;
  if (distSq > 1.0f) continue;
  const float dist = std::sqrt(distSq);
  const float score = dist + std::clamp(link.depth, 0.f, 20.f) * 0.025f;
  if (!best.valid || score < bestScore) {
   bestScore = score;
   best.valid = true;
   best.isLink = true;
   best.actor = link.actor;
   best.x = link.x0 + (link.x1 - link.x0) * t;
   best.y = link.y0 + (link.y1 - link.y0) * t;
   best.depth = link.depth;
   best.key = link.parentKey;
   best.name = link.parentName;
   best.group = link.parentGroup;
  }
 }
 return best;
}

inline float ComputeGizmoRadius(std::string_view boneName, float camDepth) {
 const float d = std::clamp(camDepth, 0.2f, 15.f);
 const std::string lo = LowerAscii(boneName);
 if (lo == "@root" || lo == "root") {
  return std::clamp(d * 0.125f, 0.08f, 0.36f);
 }
 if (lo.find("finger") != std::string::npos || lo.find("toe") != std::string::npos ||
     lo.find("eye") != std::string::npos || lo.find("lip") != std::string::npos ||
     lo.find("brow") != std::string::npos || lo.find("jaw") != std::string::npos ||
     lo.find("tongue") != std::string::npos) {
  return std::clamp(d * 0.030f, 0.014f, 0.065f);
 }
 return std::clamp(d * 0.075f, 0.042f, 0.22f);
}

inline PoseMath::Vector3 AddScaled(const PoseMath::Vector3& base,
                                   const PoseMath::Vector3& dir,
                                   float scale) {
 return {base.x + dir.x * scale, base.y + dir.y * scale, base.z + dir.z * scale};
}

// Build MMD-style 3-axis perspective rings (Red X, Green Y, Blue Z) with front/back depth cueing.
inline void BuildGizmoRings(const EaiVr::UnityMatrix4x4& view,
                            const EaiVr::UnityMatrix4x4& proj,
                            const PoseMath::Vector3& center,
                            const PoseMath::Quaternion& basisRot,
                            float radius,
                            int activeField,
                            std::vector<GizmoSegment>& outSegments,
                            std::array<RingBasis, 3>* outBasis = nullptr) {
 outSegments.clear();
 if (outBasis) *outBasis = {};
 PoseMath::Quaternion q = basisRot;
 if (!PoseMath::Normalize(q)) q = {};
 float centerX = 0.f, centerY = 0.f, centerDepth = 0.f;
 if (!ProjectPoint(view, proj, center, centerX, centerY, centerDepth)) return;

 const std::array<PoseMath::Vector3, 3> axes{
  PoseMath::Rotate(q, {1.f, 0.f, 0.f}),
  PoseMath::Rotate(q, {0.f, 1.f, 0.f}),
  PoseMath::Rotate(q, {0.f, 0.f, 1.f}),
 };
 const bool isPosMode = (activeField >= 0 && activeField <= 2);
 const bool isRotMode = (activeField >= 3 && activeField <= 5);
 const bool isScaleMode = (activeField >= 6 && activeField <= 8);
 const int activeRotAxis = isRotMode ? (activeField - 3) : -1;
 const float modeDim = (isPosMode || isScaleMode) ? 0.42f : 1.0f;

 constexpr int kSteps = 48;
 outSegments.reserve(3 * kSteps);
 for (uint8_t axis = 0; axis < 3; ++axis) {
  const auto& u = axes[(axis + 1) % 3];
  const auto& v = axes[(axis + 2) % 3];
  const bool isActive = (static_cast<int>(axis) == activeRotAxis);
  const float otherDim = (isRotMode && !isActive) ? 0.55f : 1.0f;

  std::array<float, kSteps + 1> sx{}, sy{}, sd{};
  std::array<bool, kSteps + 1> ok{};
  for (int i = 0; i <= kSteps; ++i) {
   const float a = (2.f * kPi * float(i)) / float(kSteps);
   const float ca = std::cos(a) * radius;
   const float sa = std::sin(a) * radius;
   const PoseMath::Vector3 wp{
    center.x + u.x * ca + v.x * sa,
    center.y + u.y * ca + v.y * sa,
    center.z + u.z * ca + v.z * sa,
   };
   ok[i] = ProjectPoint(view, proj, wp, sx[i], sy[i], sd[i]);
  }
  if (outBasis && ok[0] && ok[kSteps / 4]) {
   RingBasis basis{};
   basis.valid = true;
   basis.ux = sx[0] - centerX;
   basis.uy = sy[0] - centerY;
   basis.vx = sx[kSteps / 4] - centerX;
   basis.vy = sy[kSteps / 4] - centerY;
   (*outBasis)[axis] = basis;
  }
  for (int i = 0; i < kSteps; ++i) {
   if (!ok[i] || !ok[i + 1]) continue;
   const float midDepth = (sd[i] + sd[i + 1]) * 0.5f;
   const bool front = midDepth <= centerDepth + radius * 0.10f;
   GizmoSegment seg{};
   seg.x0 = sx[i];
   seg.y0 = sy[i];
   seg.x1 = sx[i + 1];
   seg.y1 = sy[i + 1];
   seg.depth = midDepth;
   seg.axis = axis;
   seg.active = isActive;
   if (isActive) {
    seg.alpha = front ? 0.98f : 0.50f;
    seg.width = front ? 3.4f : 2.0f;
   } else {
    seg.alpha = (front ? 0.90f : 0.28f) * modeDim * otherDim;
    seg.width = front ? 2.2f : 1.3f;
   }
   outSegments.push_back(seg);
  }
 }
 // Painter's order: draw farther segments first so front arcs cleanly overlap back arcs.
 std::sort(outSegments.begin(), outSegments.end(), [](const GizmoSegment& a, const GizmoSegment& b) {
  return a.depth > b.depth;
 });
}

// Build 3D XYZ axis arrows (Position mode), scale bars (Scale mode), or rotation axle indicator (Rotation mode).
inline void BuildAxisArrows(const EaiVr::UnityMatrix4x4& view,
                            const EaiVr::UnityMatrix4x4& proj,
                            const PoseMath::Vector3& center,
                            const PoseMath::Quaternion& axisRot,
                            float radius,
                            int activeField,
                            std::vector<GizmoArrow>& outArrows) {
 outArrows.clear();
 PoseMath::Quaternion q = axisRot;
 if (!PoseMath::Normalize(q)) q = {};
 float cx = 0.f, cy = 0.f, cd = 0.f;
 if (!ProjectPoint(view, proj, center, cx, cy, cd)) return;

 const std::array<PoseMath::Vector3, 3> axes{
  PoseMath::Rotate(q, {1.f, 0.f, 0.f}),
  PoseMath::Rotate(q, {0.f, 1.f, 0.f}),
  PoseMath::Rotate(q, {0.f, 0.f, 1.f}),
 };

 const bool isPosMode = (activeField >= 0 && activeField <= 2);
 const bool isRotMode = (activeField >= 3 && activeField <= 5);
 const bool isScaleMode = (activeField >= 6 && activeField <= 8);

 if (isPosMode || isScaleMode) {
  const int activeAxis = isPosMode ? activeField : (activeField - 6);
  const float len = radius * (isPosMode ? 1.38f : 1.25f);
  for (uint8_t axis = 0; axis < 3; ++axis) {
   const auto tip = AddScaled(center, axes[axis], len);
   float tx = 0.f, ty = 0.f, td = 0.f;
   if (!ProjectPoint(view, proj, tip, tx, ty, td)) continue;
   GizmoArrow arr{};
   arr.x0 = cx;
   arr.y0 = cy;
   arr.x1 = tx;
   arr.y1 = ty;
   arr.axis = axis;
   arr.active = (static_cast<int>(axis) == activeAxis);
   arr.isScale = isScaleMode;
   arr.worldLength = len;
   outArrows.push_back(arr);
  }
 } else if (isRotMode) {
  // Show the exact pivot axle line through the center for the active rotation axis.
  const uint8_t axis = static_cast<uint8_t>(activeField - 3);
  const auto pNeg = AddScaled(center, axes[axis], -radius * 1.15f);
  const auto pPos = AddScaled(center, axes[axis], radius * 1.15f);
  float x0 = 0.f, y0 = 0.f, d0 = 0.f, x1 = 0.f, y1 = 0.f, d1 = 0.f;
  if (ProjectPoint(view, proj, pNeg, x0, y0, d0) && ProjectPoint(view, proj, pPos, x1, y1, d1)) {
   GizmoArrow axle{};
   axle.x0 = x0;
   axle.y0 = y0;
   axle.x1 = x1;
   axle.y1 = y1;
   axle.axis = axis;
   axle.active = true;
   axle.isAxle = true;
   outArrows.push_back(axle);
  }
 } else {
  // Overview mode: subtle short RGB orientation ticks inside the sphere.
  const float len = radius * 0.55f;
  for (uint8_t axis = 0; axis < 3; ++axis) {
   const auto tip = AddScaled(center, axes[axis], len);
   float tx = 0.f, ty = 0.f, td = 0.f;
   if (!ProjectPoint(view, proj, tip, tx, ty, td)) continue;
   GizmoArrow arr{};
   arr.x0 = cx;
   arr.y0 = cy;
   arr.x1 = tx;
   arr.y1 = ty;
   arr.axis = axis;
   arr.active = false;
   arr.isAxle = true;
   arr.worldLength = len;
   arr.overviewTick = true;
   outArrows.push_back(arr);
  }
 }
}

struct GizmoHandlePick {
 bool valid = false;
 uint8_t part = 0; // 1 = rotation ring, 2 = axis arrow / scale bar / overview tick
 uint8_t axis = 0;
 int arrowIndex = -1;
 float score = 0.f;
};

// Hit-test the draggable gizmo handles. Ring tolerances and axis tolerances are normalized ellipse radii,
// tip tolerances give the arrow heads / scale squares a larger grab area. Axis handles are tested over the
// outward part of the shaft so the pivot itself stays neutral.
inline GizmoHandlePick PickGizmoHandleAtScreenPoint(const PreviewFrame& frame,
                                                     float normX,
                                                     float normY,
                                                     float ringRadiusNormX,
                                                     float ringRadiusNormY,
                                                     float axisRadiusNormX,
                                                     float axisRadiusNormY,
                                                     float tipRadiusNormX,
                                                     float tipRadiusNormY) {
 GizmoHandlePick best{};
 if (!frame.valid) return best;

 if (ringRadiusNormX > 1e-6f && ringRadiusNormY > 1e-6f) {
  for (const auto& seg : frame.ringSegments) {
   const float x0 = seg.x0 / ringRadiusNormX, y0 = seg.y0 / ringRadiusNormY;
   const float x1 = seg.x1 / ringRadiusNormX, y1 = seg.y1 / ringRadiusNormY;
   const float px = normX / ringRadiusNormX, py = normY / ringRadiusNormY;
   const float vx = x1 - x0, vy = y1 - y0;
   const float lenSq = vx * vx + vy * vy;
   if (lenSq < 1e-8f) continue;
   const float t = std::clamp(((px - x0) * vx + (py - y0) * vy) / lenSq, 0.f, 1.f);
   const float dx = (px - x0) - vx * t;
   const float dy = (py - y0) - vy * t;
   const float distSq = dx * dx + dy * dy;
   if (distSq > 1.0f) continue;
   const float score = std::sqrt(distSq) + 0.18f;
   if (!best.valid || score < best.score) {
    best.valid = true;
    best.part = 1;
    best.axis = seg.axis;
    best.arrowIndex = -1;
    best.score = score;
   }
  }
 }

 if (axisRadiusNormX > 1e-6f && axisRadiusNormY > 1e-6f) {
  for (int i = 0; i < static_cast<int>(frame.axisArrows.size()); ++i) {
   const auto& arrow = frame.axisArrows[static_cast<size_t>(i)];
   if (arrow.isAxle && !arrow.overviewTick) continue; // rotation axle is not a drag handle
   const float x0 = arrow.x0 / axisRadiusNormX, y0 = arrow.y0 / axisRadiusNormY;
   const float x1 = arrow.x1 / axisRadiusNormX, y1 = arrow.y1 / axisRadiusNormY;
   const float px = normX / axisRadiusNormX, py = normY / axisRadiusNormY;
   const float sx0 = x0 + (x1 - x0) * 0.18f, sy0 = y0 + (y1 - y0) * 0.18f;
   const float vx = x1 - sx0, vy = y1 - sy0;
   const float lenSq = vx * vx + vy * vy;
   float score = 1e9f;
   if (lenSq > 1e-8f) {
    const float t = std::clamp(((px - sx0) * vx + (py - sy0) * vy) / lenSq, 0.f, 1.f);
    const float dx = (px - sx0) - vx * t;
    const float dy = (py - sy0) - vy * t;
    const float distSq = dx * dx + dy * dy;
    if (distSq <= 1.0f) score = std::min(score, std::sqrt(distSq) - 0.05f);
   }
   if (tipRadiusNormX > 1e-6f && tipRadiusNormY > 1e-6f) {
    const float tx = (normX - arrow.x1) / tipRadiusNormX;
    const float ty = (normY - arrow.y1) / tipRadiusNormY;
    const float tipDistSq = tx * tx + ty * ty;
    if (tipDistSq <= 1.0f) score = std::min(score, std::sqrt(tipDistSq) * 0.6f - 0.20f);
   }
   if (score <= 1.0f && (!best.valid || score < best.score)) {
    best.valid = true;
    best.part = 2;
    best.axis = arrow.axis;
    best.arrowIndex = i;
    best.score = score;
   }
  }
 }
 return best;
}

// Map a picked handle to the bone parameter field (0..2 pos, 3..5 rot, 6..8 scale).
// Overview ticks translate by default; holding the scale modifier turns them into scale handles.
inline int ResolveGizmoHandleField(const PreviewFrame& frame,
                                   const GizmoHandlePick& pick,
                                   bool scaleModifier) {
 if (!pick.valid) return -1;
 if (pick.part == 1) return 3 + static_cast<int>(pick.axis);
 if (pick.part != 2) return -1;
 if (pick.arrowIndex < 0 || pick.arrowIndex >= static_cast<int>(frame.axisArrows.size())) return -1;
 const auto& arrow = frame.axisArrows[static_cast<size_t>(pick.arrowIndex)];
 if (arrow.overviewTick) return (scaleModifier ? 6 : 0) + static_cast<int>(arrow.axis);
 if (arrow.isScale) return 6 + static_cast<int>(arrow.axis);
 if (arrow.isAxle) return -1;
 return static_cast<int>(arrow.axis);
}

// Frozen drag state captured on mouse-down. Cursor coordinates are in owner-client pixels.
struct GizmoDrag {
 bool active = false;
 int part = 0;
 int field = -1;
 int axis = -1;
 std::string boneKey;
 float startValue = 0.f;
 int clientW = 0, clientH = 0;
 // Ring drag: captured projected ring basis relative to center.
 float centerX = 0.f, centerY = 0.f;
 float ux = 0.f, uy = 0.f, vx = 0.f, vy = 0.f;
 float prevAngle = 0.f, accumAngle = 0.f;
 // Axis drag: captured screen direction and value scaling.
 float startX = 0.f, startY = 0.f;
 float dirX = 0.f, dirY = 0.f;
 float valuePerPixel = 0.f;
};

inline bool BeginGizmoDrag(const PreviewFrame& frame,
                           const GizmoHandlePick& pick,
                           int field,
                           float startValue,
                           float clickX,
                           float clickY,
                           int clientW,
                           int clientH,
                           std::string boneKey,
                           GizmoDrag& out) {
 out = {};
 if (!frame.valid || !pick.valid || field < 0 || field > 8 || clientW <= 16 || clientH <= 16 ||
     boneKey.empty()) {
  return false;
 }
 out.part = pick.part;
 out.field = field;
 out.axis = pick.axis;
 out.boneKey = std::move(boneKey);
 out.startValue = startValue;
 out.clientW = clientW;
 out.clientH = clientH;
 if (pick.part == 1) {
  const auto& basis = frame.ringBasis[pick.axis];
  if (!basis.valid) return false;
  out.centerX = frame.centerX * clientW;
  out.centerY = frame.centerY * clientH;
  out.ux = basis.ux * clientW;
  out.uy = basis.uy * clientH;
  out.vx = basis.vx * clientW;
  out.vy = basis.vy * clientH;
  const float a11 = out.ux * out.ux + out.uy * out.uy;
  const float a12 = out.ux * out.vx + out.uy * out.vy;
  const float a22 = out.vx * out.vx + out.vy * out.vy;
  const float det = a11 * a22 - a12 * a12;
  if (det < 1e-3f) return false;
  const float dx = clickX - out.centerX, dy = clickY - out.centerY;
  const float b1 = dx * out.ux + dy * out.uy;
  const float b2 = dx * out.vx + dy * out.vy;
  const float c = (b1 * a22 - b2 * a12) / det;
  const float s = (a11 * b2 - a12 * b1) / det;
  if (std::hypot(c, s) < 1e-5f) return false;
  out.prevAngle = std::atan2(s, c);
  out.accumAngle = 0.f;
 } else if (pick.part == 2) {
  if (pick.arrowIndex < 0 || pick.arrowIndex >= static_cast<int>(frame.axisArrows.size())) return false;
  const auto& arrow = frame.axisArrows[static_cast<size_t>(pick.arrowIndex)];
  if ((arrow.isAxle && !arrow.overviewTick) || arrow.worldLength <= 0.f) return false;
  const float x0 = arrow.x0 * clientW, y0 = arrow.y0 * clientH;
  const float x1 = arrow.x1 * clientW, y1 = arrow.y1 * clientH;
  const float dx = x1 - x0, dy = y1 - y0;
  const float len = std::hypot(dx, dy);
  if (len < 6.f) return false;
  out.dirX = dx / len;
  out.dirY = dy / len;
  out.startX = clickX;
  out.startY = clickY;
  const float worldPerPixel = arrow.worldLength / len;
  // Position values are centimeters (0.01 m), scale values are unitless multipliers.
  out.valuePerPixel = field < 3 ? worldPerPixel * 100.f : worldPerPixel;
 } else {
  return false;
 }
 out.active = true;
 return true;
}

// Returns the unclamped raw value for the current cursor position. The panel clamps/rounds before applying.
inline bool UpdateGizmoDrag(GizmoDrag& drag, float cursorX, float cursorY, float& outValue) {
 if (!drag.active) return false;
 if (drag.part == 1) {
  const float a11 = drag.ux * drag.ux + drag.uy * drag.uy;
  const float a12 = drag.ux * drag.vx + drag.uy * drag.vy;
  const float a22 = drag.vx * drag.vx + drag.vy * drag.vy;
  const float det = a11 * a22 - a12 * a12;
  if (det < 1e-3f) return false;
  const float dx = cursorX - drag.centerX, dy = cursorY - drag.centerY;
  const float b1 = dx * drag.ux + dy * drag.uy;
  const float b2 = dx * drag.vx + dy * drag.vy;
  const float c = (b1 * a22 - b2 * a12) / det;
  const float s = (a11 * b2 - a12 * b1) / det;
  if (std::hypot(c, s) < 1e-5f) return false;
  const float angle = std::atan2(s, c);
  float delta = angle - drag.prevAngle;
  while (delta > kPi) delta -= 2.f * kPi;
  while (delta < -kPi) delta += 2.f * kPi;
  drag.prevAngle = angle;
  drag.accumAngle += delta;
  outValue = drag.startValue + drag.accumAngle * (180.f / kPi);
  return true;
 }
 if (drag.part == 2) {
  const float param = (cursorX - drag.startX) * drag.dirX + (cursorY - drag.startY) * drag.dirY;
  outValue = drag.startValue + param * drag.valuePerPixel;
  return true;
 }
 return false;
}

} // namespace BoneGizmo
