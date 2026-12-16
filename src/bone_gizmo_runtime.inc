struct BoneGizmoActorCache {
 std::string targetIdentity;
 ULONGLONG lastScanAt = 0;
 std::unique_ptr<Pins> pins;
 void* root = nullptr;
 std::vector<Pose::FullBone> bones;
};

struct BoneGizmoCache {
 bool active = false;
 bool cursorUnlocked = false;
 int savedCursorLockState = 0;
 bool savedCursorVisible = true;
 std::array<BoneGizmoActorCache, 2> actors;
} boneGizmoCache;

void UpdateBoneAdjustCursorUnlock(bool wantFree, bool forceRestore = false) {
#ifdef INTERACTION_NO_OVERLAY
 (void)wantFree;
 (void)forceRestore;
 return;
#else
 if (wantFree) {
  if (!InteractionPanel::Editing()) {
   if (!boneGizmoCache.cursorUnlocked) {
    int ls = 0;
    bool vis = true;
    Value(CursorGetLockState, nullptr, ls);
    Value(CursorGetVisible, nullptr, vis);
    boneGizmoCache.savedCursorLockState = ls;
    boneGizmoCache.savedCursorVisible = vis;
    boneGizmoCache.cursorUnlocked = true;
   }
   int none = 0;
   bool show = true;
   WriteValue(CursorSetLockState, nullptr, none);
   WriteValue(CursorSetVisible, nullptr, show);
  }
 } else if (boneGizmoCache.cursorUnlocked && (forceRestore || !InteractionPanel::Editing())) {
  WriteValue(CursorSetLockState, nullptr, boneGizmoCache.savedCursorLockState);
  WriteValue(CursorSetVisible, nullptr, boneGizmoCache.savedCursorVisible);
  boneGizmoCache.cursorUnlocked = false;
 }
#endif
}

void ClearBoneGizmoCache() {
 UpdateBoneAdjustCursorUnlock(false, true);
 if (boneGizmoCache.active) {
  InteractionPanel::ClearBoneGizmo();
  boneGizmoCache.active = false;
 }
 for (auto& slot : boneGizmoCache.actors) {
  slot.targetIdentity.clear();
  slot.lastScanAt = 0;
  slot.root = nullptr;
  slot.bones.clear();
  slot.pins.reset();
 }
}

const std::vector<Pose::FullBone>* ResolveBoneGizmoActorBones(int actor, ULONGLONG now) {
 if (actor < 0 || actor > 1) return nullptr;
 // Fast path: when pose is active, reuse already-pinned pose.fullBones if it contains this actor.
 if (pose.pins && !pose.fullBones.empty()) {
  for (const auto& b : pose.fullBones) {
   if (b.info.actor == actor) return &pose.fullBones;
  }
 }
 // Idle/pre-play path: cache WalkBones per actor slot, refreshing periodically or when identity changes.
 auto& slot = boneGizmoCache.actors[static_cast<size_t>(actor)];
 const std::string identity = actor == 0 ? workflow.draft.controlled : workflow.draft.target;
 const bool needsRefresh = !slot.pins || !Living(slot.root) ||
                           slot.targetIdentity != identity ||
                           slot.bones.empty() ||
                           (now - slot.lastScanAt >= 1000);
 if (needsRefresh) {
  slot.lastScanAt = now;
  auto newPins = std::make_unique<Pins>();
  void* root = nullptr;
  if (actor == 0) {
   auto leader = newPins->Keep(Call(Main));
   auto model = leader ? newPins->Keep(Call(Model, leader)) : nullptr;
   auto go = model ? newPins->Keep(Call(ModelGo, model)) : nullptr;
   if (Living(go)) root = BodyRoot(go, *newPins);
  } else if (!identity.empty()) {
   EachPartner(*newPins, [&](void*, void* g, int) {
    if (root) return;
    if (Presets::Identity(ObjectName(g)) != identity) return;
    root = BodyRoot(g, *newPins);
   });
  }
  std::vector<Pose::FullBone> scanned;
  if (root && WalkBones(root, actor, *newPins, scanned)) {
   slot.pins = std::move(newPins);
   slot.root = root;
   slot.targetIdentity = identity;
   slot.bones = std::move(scanned);
  } else {
   slot.root = nullptr;
   slot.bones.clear();
   slot.pins.reset();
   return nullptr;
  }
 }
 return &slot.bones;
}

std::string ParentBoneKey(const std::string& key) {
 const auto bar = key.find('|');
 if (bar == std::string::npos) return {};
 const auto slash = key.rfind('/');
 if (slash == std::string::npos || slash <= bar) {
  const std::string tail = key.substr(bar + 1);
  if (tail == "@root") return {};
  return key.substr(0, bar + 1) + "@root";
 }
 return key.substr(0, slash);
}

void PumpBoneGizmo() {
#ifdef INTERACTION_NO_OVERLAY
 return;
#else
 bool adjustMode = false;
 std::string activeKey;
 int activeField = -1;
 InteractionPanel::ReadBonePreviewFocus(adjustMode, activeKey, activeField);

 // Unlock Unity cursor while in Free Camera + Bone Adjustment Mode so user can aim and click bones.
 const bool wantCursorFree = adjustMode && freeCamera.enabled && GameFocused();
 UpdateBoneAdjustCursorUnlock(wantCursorFree, false);

 if (!adjustMode) {
  if (boneGizmoCache.active) {
   InteractionPanel::ClearBoneGizmo();
   boneGizmoCache.active = false;
  }
  return;
 }

 auto cam = Call(CameraMain);
 EaiLiquidD3D::CameraSnapshot camSnap{};
 if (!Living(cam) || !CaptureUnityCameraSnapshot(cam, camSnap) || !camSnap.valid) {
  if (boneGizmoCache.active) {
   InteractionPanel::ClearBoneGizmo();
   boneGizmoCache.active = false;
  }
  return;
 }

 const auto now = GetTickCount64();
 BoneGizmo::PreviewFrame frame{};
 frame.activeField = activeField;
 frame.links.reserve(192);
 frame.joints.reserve(192);

 const int activeActor = activeKey.empty() ? -1 : ((activeKey.size() >= 2 && activeKey[0] == '1' && activeKey[1] == '|') ? 1 : 0);

 for (int actor : {0, 1}) {
  const auto* bones = ResolveBoneGizmoActorBones(actor, now);
  if (!bones || bones->empty()) continue;

  int selectedIdx = -1;
  std::unordered_map<std::string, int> keyToIdx;
  keyToIdx.reserve(bones->size());
  for (int i = 0; i < static_cast<int>(bones->size()); ++i) {
   const auto& b = (*bones)[i];
   if (b.info.actor != actor) continue;
   keyToIdx[b.info.key] = i;
   if (actor == activeActor && b.info.key == activeKey) selectedIdx = i;
  }

  const std::string selParentKey = (selectedIdx >= 0) ? ParentBoneKey((*bones)[selectedIdx].info.key) : std::string{};
  const std::string selKey = (selectedIdx >= 0) ? (*bones)[selectedIdx].info.key : std::string{};

  struct ProjectedJoint {
   bool valid = false;
   float x = 0.f, y = 0.f, depth = 0.f;
  };
  std::vector<ProjectedJoint> projJoints(bones->size());
  for (int i = 0; i < static_cast<int>(bones->size()); ++i) {
   const auto& b = (*bones)[i];
   if (b.info.actor != actor || !Living(b.bone)) continue;
   const bool isSel = (i == selectedIdx);
   const bool isParentOfSel = (selectedIdx >= 0 && b.info.key == selParentKey);
   const bool isChildOfSel = (selectedIdx >= 0 && ParentBoneKey(b.info.key) == selKey);
   if (!isSel && !isParentOfSel && !isChildOfSel && !BoneGizmo::IsSkeletonDisplayBone(b.info.name)) continue;
   PoseMath::Vector3 wp{};
   float sx = 0.f, sy = 0.f, sd = 0.f;
   if (!Value(Position, b.bone, wp)) continue;
   if (!BoneGizmo::ProjectPoint(camSnap.view, camSnap.proj, wp, sx, sy, sd)) continue;
   projJoints[i] = {true, sx, sy, sd};
  }

  for (int i = 0; i < static_cast<int>(bones->size()); ++i) {
   if (!projJoints[i].valid) continue;
   const auto& b = (*bones)[i];
   const bool isSel = (i == selectedIdx);
   BoneGizmo::BoneJoint joint{};
   joint.x = projJoints[i].x;
   joint.y = projJoints[i].y;
   joint.depth = projJoints[i].depth;
   joint.actor = actor;
   joint.selected = isSel;
   joint.key = b.info.key;
   joint.name = b.info.name;
   joint.group = b.info.group;
   frame.joints.push_back(std::move(joint));

   // Connect to nearest displayed ancestor (skipping hidden intermediate/twist nodes cleanly).
   std::string curKey = ParentBoneKey(b.info.key);
   int parentIdx = -1;
   for (int hop = 0; hop < 6 && !curKey.empty(); ++hop) {
    auto it = keyToIdx.find(curKey);
    if (it != keyToIdx.end() && projJoints[it->second].valid) {
     parentIdx = it->second;
     break;
    }
    curKey = ParentBoneKey(curKey);
   }
   if (parentIdx >= 0) {
    const auto& pb = (*bones)[parentIdx];
    // Avoid drawing a giant line from ground @root to Bip001 unless @root itself is selected.
    if (pb.info.name == "@root" && parentIdx != selectedIdx && i != selectedIdx) continue;
    const float dx = projJoints[i].x - projJoints[parentIdx].x;
    const float dy = projJoints[i].y - projJoints[parentIdx].y;
    if (dx * dx + dy * dy < 1e-6f) continue;
    BoneGizmo::BoneLink link{};
    link.x0 = projJoints[parentIdx].x;
    link.y0 = projJoints[parentIdx].y;
    link.x1 = projJoints[i].x;
    link.y1 = projJoints[i].y;
    link.depth = (projJoints[parentIdx].depth + projJoints[i].depth) * 0.5f;
    link.actor = actor;
    link.selected = (parentIdx == selectedIdx);
    link.directChild = (i == selectedIdx);
    link.parentKey = pb.info.key;
    link.parentName = pb.info.name;
    link.parentGroup = pb.info.group;
    frame.links.push_back(std::move(link));
   }
  }

  // If this actor owns the active focused bone, build the MMD 3-axis rotation sphere & XYZ arrows.
  if (selectedIdx >= 0 && Living((*bones)[selectedIdx].bone)) {
   const auto& selBone = (*bones)[selectedIdx];
   PoseMath::Vector3 selPos{};
   PoseMath::Quaternion selRot{};
   if (Value(Position, selBone.bone, selPos) && PoseMath::Finite(selPos)) {
    if (!Value(WorldRotation, selBone.bone, selRot) || !PoseMath::Normalize(selRot)) selRot = {};
    PoseMath::Quaternion posAxisRot = selRot;
    if (auto pit = keyToIdx.find(selParentKey); pit != keyToIdx.end() && Living((*bones)[pit->second].bone)) {
     PoseMath::Quaternion pRot{};
     if (Value(WorldRotation, (*bones)[pit->second].bone, pRot) && PoseMath::Normalize(pRot)) {
      posAxisRot = pRot;
     }
    } else {
     Pins tmpPins;
     auto parentObj = tmpPins.Keep(Call(Parent, selBone.bone));
     PoseMath::Quaternion pRot{};
     if (Living(parentObj) && Value(WorldRotation, parentObj, pRot) && PoseMath::Normalize(pRot)) {
      posAxisRot = pRot;
     }
    }

    frame.boneLabel = selBone.info.name == "@root" ? "Root" : selBone.info.name;
    frame.boneKey = selBone.info.key;
    frame.boneActor = actor;
    float centerDepth = 1.5f;
    frame.centerVisible = BoneGizmo::ProjectPoint(camSnap.view, camSnap.proj, selPos, frame.centerX, frame.centerY, centerDepth);
    if (frame.centerVisible) {
     const float radius = BoneGizmo::ComputeGizmoRadius(selBone.info.name, centerDepth);
     frame.gizmoRadius = radius;
     const bool isPosMode = (activeField >= 0 && activeField <= 2);
     BoneGizmo::BuildGizmoRings(camSnap.view, camSnap.proj, selPos, selRot, radius, activeField, frame.ringSegments, &frame.ringBasis);
     BoneGizmo::BuildAxisArrows(camSnap.view, camSnap.proj, selPos, isPosMode ? posAxisRot : selRot, radius, activeField, frame.axisArrows);
    }
   }
  }
 }

 frame.valid = !frame.joints.empty() || frame.centerVisible;
 if (!frame.valid) {
  if (boneGizmoCache.active) {
   InteractionPanel::ClearBoneGizmo();
   boneGizmoCache.active = false;
  }
  return;
 }

 InteractionPanel::UpdateBoneGizmo(frame);
 boneGizmoCache.active = true;
#endif
}
