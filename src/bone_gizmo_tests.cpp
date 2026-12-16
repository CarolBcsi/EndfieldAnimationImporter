#include "bone_gizmo.h"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace {

EaiVr::UnityMatrix4x4 MakePerspectiveProj(float vfovDeg, float aspect, float zn, float zf) {
 const float f = 1.0f / std::tan(vfovDeg * 0.5f * BoneGizmo::kPi / 180.0f);
 EaiVr::UnityMatrix4x4 p{};
 p.m[0] = f / aspect;
 p.m[5] = f;
 p.m[10] = -(zf + zn) / (zf - zn);
 p.m[11] = -1.0f;
 p.m[14] = -(2.0f * zf * zn) / (zf - zn);
 return p;
}

void TestProjectPoint() {
 // Camera at (0, 1, -2) looking along +Z (identity rotation)
 const auto view = EaiVr::BuildUnityViewMatrix({{0.f, 1.f, -2.f}, {0.f, 0.f, 0.f, 1.f}});
 const auto proj = MakePerspectiveProj(60.f, 16.f / 9.f, 0.05f, 100.f);

 float x = 0.f, y = 0.f, depth = 0.f;
 // Point directly in front at (0, 1, 0) -> screen center (0.5, 0.5), depth = 2.0
 assert(BoneGizmo::ProjectPoint(view, proj, {0.f, 1.f, 0.f}, x, y, depth));
 assert(std::abs(x - 0.5f) < 1e-4f);
 assert(std::abs(y - 0.5f) < 1e-4f);
 assert(std::abs(depth - 2.0f) < 1e-4f);

 // Point to the right (+X) and up (+Y) -> x > 0.5, y < 0.5 (top-left origin)
 assert(BoneGizmo::ProjectPoint(view, proj, {0.5f, 1.5f, 0.f}, x, y, depth));
 assert(x > 0.5f && y < 0.5f);

 // Point behind camera -> rejected
 assert(!BoneGizmo::ProjectPoint(view, proj, {0.f, 1.f, -3.f}, x, y, depth));
}

void TestGizmoRingsAndDepthSorting() {
 const auto view = EaiVr::BuildUnityViewMatrix({{0.f, 1.f, -2.f}, {0.f, 0.f, 0.f, 1.f}});
 const auto proj = MakePerspectiveProj(60.f, 16.f / 9.f, 0.05f, 100.f);

 std::vector<BoneGizmo::GizmoSegment> segs;
 std::array<BoneGizmo::RingBasis, 3> basis{};
 // Active rotation X (field = 3)
 BoneGizmo::BuildGizmoRings(view, proj, {0.f, 1.f, 0.f}, {0.f, 0.f, 0.f, 1.f}, 0.12f, 3, segs, &basis);
 assert(segs.size() == 3 * 48);
 // The Z ring (X/Y plane) is fully facing the camera; its projected basis spans both screen axes.
 assert(basis[2].valid && std::hypot(basis[2].ux, basis[2].uy) > 0.01f && std::hypot(basis[2].vx, basis[2].vy) > 0.01f);

 int activeCount = 0;
 float maxFrontAlpha = 0.f, minBackAlpha = 1.f;
 for (size_t i = 0; i < segs.size(); ++i) {
  if (i > 0) assert(segs[i - 1].depth >= segs[i].depth - 1e-5f); // back-to-front sorted
  if (segs[i].active) {
   assert(segs[i].axis == 0);
   ++activeCount;
   maxFrontAlpha = std::max(maxFrontAlpha, segs[i].alpha);
   minBackAlpha = std::min(minBackAlpha, segs[i].alpha);
  }
 }
 assert(activeCount == 48);
 assert(maxFrontAlpha > minBackAlpha + 0.3f); // front arcs clearly brighter than back arcs
}

void TestAxisArrows() {
 const auto view = EaiVr::BuildUnityViewMatrix({{0.f, 1.f, -2.f}, {0.f, 0.f, 0.f, 1.f}});
 const auto proj = MakePerspectiveProj(60.f, 16.f / 9.f, 0.05f, 100.f);

 std::vector<BoneGizmo::GizmoArrow> arrows;
 // Position Y (field = 1)
 BoneGizmo::BuildAxisArrows(view, proj, {0.f, 1.f, 0.f}, {0.f, 0.f, 0.f, 1.f}, 0.12f, 1, arrows);
 assert(arrows.size() == 3);
 assert(!arrows[0].active && arrows[1].active && !arrows[2].active);
 assert(!arrows[1].isScale && !arrows[1].isAxle);

 // Scale Z (field = 8)
 BoneGizmo::BuildAxisArrows(view, proj, {0.f, 1.f, 0.f}, {0.f, 0.f, 0.f, 1.f}, 0.12f, 8, arrows);
 assert(arrows.size() == 3);
 assert(arrows[2].active && arrows[2].isScale);

 // Rotation Z (field = 5) -> single rotation axle line
 BoneGizmo::BuildAxisArrows(view, proj, {0.f, 1.f, 0.f}, {0.f, 0.f, 0.f, 1.f}, 0.12f, 5, arrows);
 assert(arrows.size() == 1);
 assert(arrows[0].axis == 2 && arrows[0].isAxle && arrows[0].active);
}

void TestHelpers() {
 const float rFinger = BoneGizmo::ComputeGizmoRadius("Bip001_L_Finger1", 1.5f);
 const float rArm = BoneGizmo::ComputeGizmoRadius("Bip001_R_UpperArm", 1.5f);
 const float rRoot = BoneGizmo::ComputeGizmoRadius("@root", 1.5f);
 assert(rFinger < rArm && rArm < rRoot);

 // Full core humanoid limb chain including Forearm (regression: must not be excluded by "ear" substring!)
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_Pelvis"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_Spine"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_Spine1"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_Spine2"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_Neck"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_Head"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_L_Clavicle"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_L_UpperArm"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_L_Forearm"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_L_Hand"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_R_UpperArm"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_R_Forearm"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_R_Hand"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_L_Thigh"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_L_Calf"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_L_Foot"));
 assert(BoneGizmo::IsSkeletonDisplayBone("Bip001_L_Toe0"));

 // Accessories, hair, ears, twists, helpers remain excluded.
 assert(!BoneGizmo::IsSkeletonDisplayBone("Bip001_Hair_01"));
 assert(!BoneGizmo::IsSkeletonDisplayBone("Bip001_Head_Ear_L"));
 assert(!BoneGizmo::IsSkeletonDisplayBone("Bip001_LUpArmTwist"));
 assert(!BoneGizmo::IsSkeletonDisplayBone("Bip001_L_Forearm_Twist"));
 assert(!BoneGizmo::IsSkeletonDisplayBone("LipMUpJoint"));
}

void TestPickBoneAtScreenPoint() {
 BoneGizmo::PreviewFrame frame{};
 frame.valid = true;

 BoneGizmo::BoneJoint upperArm{};
 upperArm.x = 0.40f; upperArm.y = 0.40f; upperArm.depth = 2.0f;
 upperArm.actor = 1; upperArm.key = "1|Bip001_L_UpperArm"; upperArm.name = "Bip001_L_UpperArm"; upperArm.group = "手臂";

 BoneGizmo::BoneJoint forearmFront{};
 forearmFront.x = 0.50f; forearmFront.y = 0.50f; forearmFront.depth = 1.6f;
 forearmFront.actor = 1; forearmFront.key = "1|Bip001_L_Forearm"; forearmFront.name = "Bip001_L_Forearm"; forearmFront.group = "手臂";

 BoneGizmo::BoneJoint backOverlap{};
 backOverlap.x = 0.502f; backOverlap.y = 0.500f; backOverlap.depth = 3.2f;
 backOverlap.actor = 0; backOverlap.key = "0|Bip001_R_Forearm"; backOverlap.name = "Bip001_R_Forearm"; backOverlap.group = "手臂";

 frame.joints = {upperArm, forearmFront, backOverlap};

 BoneGizmo::BoneLink armLink{};
 armLink.x0 = 0.40f; armLink.y0 = 0.40f; armLink.x1 = 0.50f; armLink.y1 = 0.50f;
 armLink.depth = 1.8f; armLink.actor = 1;
 armLink.parentKey = upperArm.key; armLink.parentName = upperArm.name; armLink.parentGroup = upperArm.group;
 frame.links = {armLink};

 // 1) Clicking near overlapping joints picks the shallower (front) joint.
 const auto pJoint = BoneGizmo::PickBoneAtScreenPoint(frame, 0.501f, 0.500f, 0.015f, 0.025f, 0.008f, 0.012f);
 assert(pJoint.valid && !pJoint.isLink);
 assert(pJoint.key == "1|Bip001_L_Forearm");
 assert(pJoint.actor == 1);

 // 2) Clicking the midpoint along the arm link (away from joint dots) selects parent UpperArm.
 const auto pLink = BoneGizmo::PickBoneAtScreenPoint(frame, 0.45f, 0.45f, 0.015f, 0.025f, 0.008f, 0.012f);
 assert(pLink.valid && pLink.isLink);
 assert(pLink.key == "1|Bip001_L_UpperArm");

 // 3) Clicking far away misses cleanly.
 const auto pMiss = BoneGizmo::PickBoneAtScreenPoint(frame, 0.80f, 0.80f, 0.015f, 0.025f, 0.008f, 0.012f);
 assert(!pMiss.valid);
}



void TestGizmoHandlePickingAndDrag() {
 BoneGizmo::PreviewFrame frame{};
 frame.valid = true;
 frame.centerVisible = true;
 frame.centerX = 0.5f;
 frame.centerY = 0.5f;
 frame.ringBasis[2].valid = true;
 frame.ringBasis[2].ux = 0.1f;   // +X right in screen space
 frame.ringBasis[2].uy = 0.0f;
 frame.ringBasis[2].vx = 0.0f;
 frame.ringBasis[2].vy = -0.1f;  // +Y up in screen space

 BoneGizmo::GizmoSegment ringSeg{};
 ringSeg.x0 = 0.58f; ringSeg.y0 = 0.5f;
 ringSeg.x1 = 0.58f; ringSeg.y1 = 0.52f;
 ringSeg.axis = 2;
 frame.ringSegments.push_back(ringSeg);

 BoneGizmo::GizmoArrow posX{};
 posX.x0 = 0.5f; posX.y0 = 0.5f; posX.x1 = 0.6f; posX.y1 = 0.5f;
 posX.axis = 0; posX.worldLength = 0.12f;
 frame.axisArrows.push_back(posX);

 // Pick ring near its drawn arc.
 const auto ringPick = BoneGizmo::PickGizmoHandleAtScreenPoint(frame, 0.58f, 0.51f, 0.01f, 0.01f, 0.008f, 0.008f, 0.012f, 0.012f);
 assert(ringPick.valid && ringPick.part == 1 && ringPick.axis == 2);
 assert(BoneGizmo::ResolveGizmoHandleField(frame, ringPick, false) == 5);

 // Pick arrow near its tip and map it to position X.
 const auto axisPick = BoneGizmo::PickGizmoHandleAtScreenPoint(frame, 0.595f, 0.5f, 0.01f, 0.01f, 0.008f, 0.008f, 0.012f, 0.012f);
 assert(axisPick.valid && axisPick.part == 2 && axisPick.axis == 0 && axisPick.arrowIndex == 0);
 assert(BoneGizmo::ResolveGizmoHandleField(frame, axisPick, false) == 0);

 // The pivot itself is neutral, and far clicks miss.
 assert(!BoneGizmo::PickGizmoHandleAtScreenPoint(frame, 0.5f, 0.5f, 0.01f, 0.01f, 0.008f, 0.008f, 0.012f, 0.012f).valid);
 assert(!BoneGizmo::PickGizmoHandleAtScreenPoint(frame, 0.9f, 0.2f, 0.01f, 0.01f, 0.008f, 0.008f, 0.012f, 0.012f).valid);

 // Begin an axis drag from the tip: 100 px arrow = 0.12 m -> 0.12 cm per px.
 BoneGizmo::GizmoDrag drag{};
 assert(BoneGizmo::BeginGizmoDrag(frame, axisPick, 0, 0.f, 600.f, 500.f, 1000, 1000, "0|Bip001_L_Forearm", drag));
 assert(drag.active && drag.part == 2 && drag.field == 0 && drag.axis == 0);
 float value = 0.f;
 assert(BoneGizmo::UpdateGizmoDrag(drag, 650.f, 500.f, value));
 assert(std::abs(value - 6.f) < 1e-3f); // 50 px * 0.12 cm/px
 assert(BoneGizmo::UpdateGizmoDrag(drag, 550.f, 500.f, value));
 assert(std::abs(value + 6.f) < 1e-3f);

 // Rotation drag using the Z ring above (U right, V up): click +U (angle 0), then +V (+90 deg), -U (+180 deg).
 const auto ringPickZ = BoneGizmo::PickGizmoHandleAtScreenPoint(frame, 0.58f, 0.51f, 0.01f, 0.01f, 0.008f, 0.008f, 0.012f, 0.012f);
 BoneGizmo::GizmoDrag rotDrag{};
 assert(BoneGizmo::BeginGizmoDrag(frame, ringPickZ, 5, 10.f, 600.f, 500.f, 1000, 1000, "0|Bip001_L_Forearm", rotDrag));
 assert(rotDrag.active && rotDrag.part == 1 && rotDrag.field == 5);
 float rot = 0.f;
 assert(BoneGizmo::UpdateGizmoDrag(rotDrag, 500.f, 400.f, rot)); // +V -> +90 deg
 assert(std::abs(rot - 100.f) < 0.01f);
 assert(BoneGizmo::UpdateGizmoDrag(rotDrag, 400.f, 500.f, rot)); // -U -> +180 deg
 assert(std::abs(rot - 190.f) < 0.01f);
 assert(BoneGizmo::UpdateGizmoDrag(rotDrag, 500.f, 600.f, rot)); // -V -> +270 deg
 assert(std::abs(rot - 280.f) < 0.01f);
 assert(BoneGizmo::UpdateGizmoDrag(rotDrag, 600.f, 500.f, rot)); // +U -> +360 deg (continuous, not snapped back)
 assert(std::abs(rot - 370.f) < 0.01f);

 // Rotation axle lines are never draggable handles.
 BoneGizmo::PreviewFrame axleFrame{};
 axleFrame.valid = true;
 BoneGizmo::GizmoArrow axle{};
 axle.x0 = 0.4f; axle.y0 = 0.5f; axle.x1 = 0.6f; axle.y1 = 0.5f;
 axle.axis = 1; axle.isAxle = true; axle.active = true;
 axleFrame.axisArrows.push_back(axle);
 assert(!BoneGizmo::PickGizmoHandleAtScreenPoint(axleFrame, 0.55f, 0.5f, 0.01f, 0.01f, 0.008f, 0.008f, 0.012f, 0.012f).valid);

 // Overview ticks translate by default and scale with the modifier.
 BoneGizmo::PreviewFrame overviewFrame{};
 overviewFrame.valid = true;
 BoneGizmo::GizmoArrow tick{};
 tick.x0 = 0.5f; tick.y0 = 0.5f; tick.x1 = 0.56f; tick.y1 = 0.5f;
 tick.axis = 1; tick.isAxle = true; tick.overviewTick = true; tick.worldLength = 0.066f;
 overviewFrame.axisArrows.push_back(tick);
 const auto tickPick = BoneGizmo::PickGizmoHandleAtScreenPoint(overviewFrame, 0.55f, 0.5f, 0.01f, 0.01f, 0.008f, 0.008f, 0.012f, 0.012f);
 assert(tickPick.valid && tickPick.part == 2 && tickPick.axis == 1);
 assert(BoneGizmo::ResolveGizmoHandleField(overviewFrame, tickPick, false) == 1);
 assert(BoneGizmo::ResolveGizmoHandleField(overviewFrame, tickPick, true) == 7);

 // Degenerate ring bases reject the drag cleanly instead of producing NaNs.
 BoneGizmo::PreviewFrame flatFrame = frame;
 flatFrame.ringBasis[2] = {true, 0.1f, 0.f, 0.2f, 0.f};
 BoneGizmo::GizmoDrag flatDrag{};
 assert(!BoneGizmo::BeginGizmoDrag(flatFrame, ringPickZ, 5, 0.f, 600.f, 500.f, 1000, 1000, "0|Bip001_L_Forearm", flatDrag));
}

void TestGizmoAxisSelection() {
 int mode = -1;
 // Direct key from overview activates the remembered mode's matching axis.
 assert(BoneGizmo::GizmoAxisSelection(-1, 1, 0, false, mode) == 1 && mode == 0);
 assert(BoneGizmo::GizmoAxisSelection(-1, 0, 2, false, mode) == 6 && mode == 2);
 assert(BoneGizmo::GizmoAxisSelection(-1, 2, 1, false, mode) == 5 && mode == 1);
 // Direct key while a field is active keeps its mode and switches axis.
 assert(BoneGizmo::GizmoAxisSelection(4, 0, 0, false, mode) == 3 && mode == 1);
 assert(BoneGizmo::GizmoAxisSelection(7, 1, 0, false, mode) == 7 && mode == 2);
 // Cycling wraps X -> Y -> Z -> X in every mode.
 assert(BoneGizmo::GizmoAxisSelection(0, 0, 0, true, mode) == 1 && mode == 0);
 assert(BoneGizmo::GizmoAxisSelection(1, 0, 0, true, mode) == 2 && mode == 0);
 assert(BoneGizmo::GizmoAxisSelection(2, 0, 0, true, mode) == 0 && mode == 0);
 assert(BoneGizmo::GizmoAxisSelection(4, 0, 0, true, mode) == 5 && mode == 1);
 assert(BoneGizmo::GizmoAxisSelection(5, 0, 0, true, mode) == 3 && mode == 1);
 assert(BoneGizmo::GizmoAxisSelection(7, 0, 0, true, mode) == 8 && mode == 2);
 // Cycling from overview advances the remembered axis and activates the remembered mode.
 assert(BoneGizmo::GizmoAxisSelection(-1, 0, 0, true, mode) == 1 && mode == 0);
 assert(BoneGizmo::GizmoAxisSelection(-1, 2, 1, true, mode) == 3 && mode == 1);
}

void TestGizmoModeSelection() {
 int axis = -1;
 // Direct mode keys from overview activate the remembered axis in that mode.
 assert(BoneGizmo::GizmoModeSelection(-1, 0, 1, false, axis) == 1 && axis == 1);
 assert(BoneGizmo::GizmoModeSelection(-1, 1, 2, false, axis) == 5 && axis == 2);
 assert(BoneGizmo::GizmoModeSelection(-1, 2, 0, false, axis) == 6 && axis == 0);
 // Direct mode keys while a field is active keep that axis.
 assert(BoneGizmo::GizmoModeSelection(4, 0, 0, false, axis) == 1 && axis == 1);
 assert(BoneGizmo::GizmoModeSelection(0, 2, 2, false, axis) == 6 && axis == 0);
 assert(BoneGizmo::GizmoModeSelection(8, 1, 0, false, axis) == 5 && axis == 2);
 // Cycling wraps position -> rotation -> scale -> position and keeps the axis.
 assert(BoneGizmo::GizmoModeSelection(-1, 0, 1, true, axis) == 4 && axis == 1);
 assert(BoneGizmo::GizmoModeSelection(0, 0, 0, true, axis) == 3 && axis == 0);
 assert(BoneGizmo::GizmoModeSelection(4, 0, 0, true, axis) == 7 && axis == 1);
 assert(BoneGizmo::GizmoModeSelection(8, 0, 0, true, axis) == 2 && axis == 2);
 assert(BoneGizmo::GizmoModeSelection(6, 2, 2, true, axis) == 0 && axis == 0);
}

} // namespace

int main() {
 TestProjectPoint();
 TestGizmoRingsAndDepthSorting();
 TestAxisArrows();
 TestHelpers();
 TestPickBoneAtScreenPoint();
 TestGizmoHandlePickingAndDrag();
 TestGizmoAxisSelection();
 TestGizmoModeSelection();
 std::puts("bone_gizmo_tests: ALL PASSED");
 return 0;
}
