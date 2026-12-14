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
 // Active rotation X (field = 3)
 BoneGizmo::BuildGizmoRings(view, proj, {0.f, 1.f, 0.f}, {0.f, 0.f, 0.f, 1.f}, 0.12f, 3, segs);
 assert(segs.size() == 3 * 48);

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

} // namespace

int main() {
 TestProjectPoint();
 TestGizmoRingsAndDepthSorting();
 TestAxisArrows();
 TestHelpers();
 TestPickBoneAtScreenPoint();
 std::puts("bone_gizmo_tests: ALL PASSED");
 return 0;
}
