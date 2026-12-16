struct MouthRuntime {
 bool insertedDuringPlayback=false;
 MouthContact::Attachment target=MouthContact::Attachment::Off;
 bool wrote=false,rebind=false;
 bool loopRequested=false,loopPlaying=false,rootTouching=false;
 std::string status="吸附未啟用",meshName,rootMeshName;
 std::filesystem::path meshIni;
 MouthContact::Probe geometry{};
 std::filesystem::path bufferFile;
 ExternalMesh::Bytes sourceBytes,followBytes;
 std::vector<size_t> vertices,triangles;
 std::vector<float> rotationWeights;
 std::vector<PoseMath::Vector3> lipFrameVertices;
 std::vector<float> contactRayHits;
 std::array<std::vector<float>,3> sectionHits;
 using Submit=BOOL (WINAPI*)(const wchar_t*,const void*,UINT);
 using SubmitInstance=BOOL (WINAPI*)(const wchar_t*,uint64_t,float,float,float,const void*,UINT);
 using SetBaseline=BOOL (WINAPI*)(const wchar_t*,const void*,UINT);
 using SetCamera=void (WINAPI*)(float,float,float);
 using GetDebug=void (WINAPI*)(int*,int*,float*,float*,float*,ULONGLONG*,ULONGLONG*,UINT*);
 using RenderCount=ULONGLONG (WINAPI*)();
 Submit submit=nullptr;
 SubmitInstance submitInstance=nullptr;
 SetBaseline setBaseline=nullptr;
 SetCamera setCamera=nullptr;
 GetDebug getDebug=nullptr;
 RenderCount renderCount=nullptr;
 uint64_t submittedSlot=0;
 FILETIME baselineTime{};
 bool baselineSidecar=false,baselineSent=false,submitted=false,following=false;
 PoseMath::Quaternion followRotation{};
 ULONGLONG nextBaselineCheck=0,submittedAt=0,lastTrace=0,renderCountAtSubmit=0,faceWrites=0;
 unsigned long long rootAudioPlays=0;

 std::unique_ptr<Pins> pins;
 void* pelvis=nullptr;
 void* jaw=nullptr;
 void* lipUp=nullptr;
 void* lipDown=nullptr;
 void* lipLeft=nullptr;
 void* lipRight=nullptr;
 void* eyeLeft=nullptr;
 void* eyeRight=nullptr;
 std::array<void*,4> handAnchorBones{};
 void* targetPelvis=nullptr;
 void* chestLeft=nullptr;
 void* chestRight=nullptr;
 void* chestParent=nullptr;
 void* chestHead=nullptr;
 void* footL=nullptr;
 void* toeL=nullptr;
 void* calfL=nullptr;
 void* footR=nullptr;
 void* toeR=nullptr;
 void* calfR=nullptr;
 void* armpitUpperL=nullptr;
 void* armpitUpperR=nullptr;
 void* armpitSpine=nullptr;
 void* armpitHead=nullptr;
 int footMode=0;
 float footClearanceCm=4.2f;
 std::array<float,3> footRotDeg{0.f,0.f,0.f};
 MouthContact::AttachmentOffset footDoubleOffsetCm{0.f,0.f,0.f};
 bool footPreviewPinned=false;
 MouthContact::FootGeometry lastFootGeom{};
 bool lastFootAlert=false;
 int footActiveSide=0,armpitActiveSide=0;
 bool footIsDouble=false;
 float toeCurlPhase=0.f,toeCurlL=0.f,toeCurlR=0.f,footSpreadAngle=0.f;
 struct ToeBoneWrite {
  void* bone=nullptr;
  PoseMath::Quaternion baseRotation{},writtenRotation{};
  bool rotated=false;
 };
 ToeBoneWrite toeWriteL{},toeWriteR{},footWriteL{},footWriteR{};
 bool paizuriHasPrev=false,paizuriHasBasePrev=false;
 float paizuriRubActivity=0.f,paizuriPrevBaseDist=0.f,paizuriPrevApproachSpeed=0.f,paizuriImpactPulse=0.f;
 PoseMath::Vector3 paizuriPrevShaft{};
 PoseMath::Vector3 paizuriPrevAnchor{};
 PoseMath::Vector3 pelvicAnchorLocal{};
 MouthContact::AttachmentAxes pelvicAxesLocal{};
 MouthContact::AttachmentOffsets attachmentOffsets{};
 int impactVolume=100; // Legacy pair serialization.
 struct LowerFaceBone {
  void* bone;void* parent;
  PoseMath::Vector3 basePosition{},writtenPosition{};
  PoseMath::Quaternion baseRotation{},writtenRotation{};
  bool moved=false,rotated=false;
 };
 std::vector<LowerFaceBone> lowerFace;
 struct FaceShape {void* renderer;void* mesh;int index;float base=0,written=0;bool changed=false;};
 std::vector<FaceShape> faceShapes;
 ReferenceMatrix inverseBind{};
 PoseMath::Vector3 mouthOffset{},mouthRight{},mouthUp{},mouthOut{};
 uint64_t sourceLease=0,targetLease=0,attemptedTarget=0;
 MouthContact::LipOpening lips;
 PoseMath::Quaternion base{},written{};
 bool liquidPelvisInserted=false;
 PoseMath::Vector3 liquidPelvisPos{};
 PoseMath::Vector3 liquidPelvisOutDir{0.f,-0.3f,1.f};
 bool liquidMouthInserted=false;
 PoseMath::Vector3 liquidMouthLeftPos{};
 PoseMath::Vector3 liquidMouthRightPos{};
 PoseMath::Vector3 liquidMouthOutDir{0.f,-0.2f,1.f};
} mouthContact;

struct AttachmentMarkerState{
 MouthContact::Attachment target=MouthContact::Attachment::Off;
 ULONGLONG expires=0,retryAt=0;
 std::optional<PoseMath::Vector3> world,screen;
 std::unique_ptr<Pins> pins;
 std::string identity;
 void* root=nullptr;
 std::array<void*,6> bones{};
} attachmentMarker, footPreviewMarker;

void RequestAttachmentMarker(MouthContact::Attachment target){
 if(attachmentMarker.target!=target){
  attachmentMarker.identity.clear();
  attachmentMarker.screen.reset();
 }
 attachmentMarker.target=target;
 attachmentMarker.expires=GetTickCount64()+MouthContact::AttachmentMarkerMs;
}

void MarkAttachmentWorld(MouthContact::Attachment target,PoseMath::Vector3 point){
 if(attachmentMarker.target==target&&MouthContact::AttachmentMarkerVisible(GetTickCount64(),attachmentMarker.expires)&&EditsPlayingAttachment())
  attachmentMarker.world=point;
}

// Each lane owns its submitted PCM buffer until its source voice is destroyed.
struct EffectLane {
 IXAudio2SourceVoice* voice=nullptr;
 ExternalMesh::Bytes wave;
 XAUDIO2_BUFFER buffer{};
 bool started=false;
 int level=-1;
 std::filesystem::path file;
 void Clear(){
  if(voice){voice->DestroyVoice();voice=nullptr;}
  wave.clear();file.clear();buffer={};started=false;level=-1;
 }
};
struct MoanContactGrace {
 ULONGLONG until=0;
 bool Active(bool eligible,bool contact,ULONGLONG now){
  if(!eligible)until=0;
  else if(contact)until=now+500;
  return now<until;
 }
};
struct InteractionAudio {
 IXAudio2* engine=nullptr;
 IXAudio2MasteringVoice* master=nullptr;
 std::array<EffectLane,6> lanes;
 bool burst=false;
 MoanContactGrace moanGrace;
 void Stop(int index){
  auto& lane=lanes[index];
  if(lane.voice&&lane.started){lane.voice->Stop();lane.started=false;}
 }
 void Clear(){
  for(auto& lane:lanes)lane.Clear();
  if(master){master->DestroyVoice();master=nullptr;}
  if(engine){engine->Release();engine=nullptr;}
  burst=false;moanGrace={};
 }
 bool Play(int index,const std::filesystem::path& file,int volume,bool loop){
  auto& lane=lanes[index];
  if(!volume){Stop(index);return false;}
  if(lane.file!=file){
   lane.Clear();lane.file=file;
   if(!engine&&FAILED(XAudio2Create(&engine)))return false;
   if(!master&&FAILED(engine->CreateMasteringVoice(&master)))return false;
   try{lane.wave=ExternalMesh::Read(moduleFolder/L"audio"/file);}
   catch(const std::exception& e){Log(std::string("Audio read: ")+e.what());return false;}
   WAVEFORMATEX fmt{WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
   size_t pos=12;
   while(pos+8<=lane.wave.size()){
    const auto size=ExternalMesh::Get<uint32_t>(lane.wave,pos+4);
    if(size>lane.wave.size()-pos-8)break;
    if(!std::memcmp(lane.wave.data()+pos,"data",4)){
     if(FAILED(engine->CreateSourceVoice(&lane.voice,&fmt)))return false;
     XAUDIO2_BUFFER buffer{};
     buffer.AudioBytes=size;buffer.pAudioData=lane.wave.data()+pos+8;
     buffer.Flags=XAUDIO2_END_OF_STREAM;buffer.LoopCount=loop?XAUDIO2_LOOP_INFINITE:0;
     lane.buffer=buffer;break;
    }
    pos+=8+size+(size&1);
   }
  }
  if(!lane.voice)return false;
  if(lane.level!=volume){lane.voice->SetVolume(float(volume)/100.f);lane.level=volume;}
  if(loop&&lane.started)return true;
  XAUDIO2_VOICE_STATE state{};lane.voice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
  if(!loop||!state.BuffersQueued){
   lane.voice->Stop();lane.voice->FlushSourceBuffers();
   if(FAILED(lane.voice->SubmitSourceBuffer(&lane.buffer)))return false;
  }
  lane.started=SUCCEEDED(lane.voice->Start());
  return lane.started;
 }
} interactionAudio;
std::filesystem::path VoiceClip(const wchar_t* name){
 return std::filesystem::path(soundSettings.voice==2?L"deep":L"light")/name;
}
bool PlayPelvicAudio(){if(!soundSettings.soundLink)return false;return interactionAudio.Play(0,L"papaAudio.wav",soundSettings.impact,false);}
void StopPelvicAudio(){interactionAudio.Clear();}
void UpdateMouthAudio(bool touching){
 if(!soundSettings.soundLink)touching=false;
 mouthContact.loopRequested=touching;
 if(touching){
  mouthContact.loopPlaying=interactionAudio.Play(1,L"mouthAudio.wav",soundSettings.wet,true);
  if(soundSettings.voice&&soundSettings.voiceVolume>0)interactionAudio.Play(2,VoiceClip(L"oral.wav"),soundSettings.voiceVolume,true);
  else interactionAudio.Stop(2);
 }else{
  interactionAudio.Stop(1);interactionAudio.Stop(2);mouthContact.loopPlaying=false;
 }
}
void UpdatePaizuriAudio(bool rubbing){
 if(!soundSettings.soundLink)rubbing=false;
 mouthContact.loopRequested=rubbing;
 interactionAudio.Stop(2);
 if(rubbing){
  mouthContact.loopPlaying=interactionAudio.Play(1,L"mouthAudio.wav",soundSettings.wet,true);
 }else{
  interactionAudio.Stop(1);mouthContact.loopPlaying=false;
 }
}
void UpdateInteractionVoice(bool playing,bool burst,bool suppressEndBubble=false){
 if(!soundSettings.soundLink){
  interactionAudio.Stop(3);interactionAudio.Stop(4);interactionAudio.Stop(5);
  interactionAudio.burst=playing&&burst;
  return;
 }
 const auto now=GetTickCount64();
 const bool voiceOn=soundSettings.voice&&soundSettings.voiceVolume>0;
 const bool autoMoan=soundSettings.autoClimaxNoInsert&&mouthContact.target!=MouthContact::Attachment::Mouth;
 const bool eligible=playing&&voiceOn&&!burst&&
  (mouthContact.target==MouthContact::Attachment::Pelvis||
   mouthContact.target==MouthContact::Attachment::Chest||
   mouthContact.target==MouthContact::Attachment::Foot||
   mouthContact.target==MouthContact::Attachment::Armpit||autoMoan);
 if(interactionAudio.moanGrace.Active(eligible,mouthContact.insertedDuringPlayback||autoMoan,now)){
  interactionAudio.Play(3,VoiceClip(L"moan.wav"),soundSettings.voiceVolume,true);
 }else{
  interactionAudio.Stop(3);
 }
 if(playing&&burst&&!interactionAudio.burst){
  if(voiceOn)interactionAudio.Play(4,VoiceClip(L"climax.wav"),soundSettings.voiceVolume,false);
 }
 if(playing&&!burst&&interactionAudio.burst&&soundSettings.climax&&!suppressEndBubble){
  interactionAudio.Play(5,L"climaxBubble.wav",soundSettings.climax,false);
 }
 if(!playing||!burst||!voiceOn)interactionAudio.Stop(4);
 if(!playing||!soundSettings.climax)interactionAudio.Stop(5);
 interactionAudio.burst=playing&&burst;
}

Presets::Json AttachmentOffsetsJson(const MouthContact::AttachmentOffsets& offsets){
 auto data=Presets::Json::object();
 for(size_t i=0;i<MouthContact::AttachmentCount;++i)
  data[std::string(MouthContact::AttachmentKeys[i+1])]=offsets[i];
 return data;
}

Presets::Json AttachmentState(){
 using enum MouthContact::Attachment;
 const auto settings=AttachmentSettings(workflow.draft);
 return {{"enabled",settings.target==Mouth},{"target",MouthContact::AttachmentKey(settings.target)},
         {"status",AttachmentStatus()},{"attachment_offsets_cm",AttachmentOffsetsJson(settings.offsets)},
         {"pelvic_offset_cm",settings.offsets[1][2]},{"pelvic_audio_volume",settings.volume},
         {"hand_touch_partner",settings.handTouchPartner},{"hand_touch_controlled",settings.handTouchControlled},
         {"hand_palm_pos",settings.handPalmPosPct},{"hand_offset_cm",settings.handOffsetCm},
         {"foot_mode",settings.footMode},{"foot_clearance_cm",settings.footClearanceCm},
         {"foot_rot_deg",settings.footRotDeg},{"foot_double_offset_cm",settings.footDoubleOffsetCm},
         {"foot_preview",mouthContact.footPreviewPinned}};
}

void RemoveMouthLayer(){
 for(auto& part:mouthContact.lowerFace){
  if(part.moved){
   PoseMath::Vector3 current{};
   if(Living(part.bone)&&Value(LocalPosition,part.bone,current)&&
      PoseMath::SamePosition(current,part.writtenPosition)){
    void* args[]{&part.basePosition};Call(SetLocalPosition,part.bone,args);
   }
   part.moved=false;
  }
  if(part.rotated){
   PoseMath::Quaternion current{};
   if(Living(part.bone)&&Rotation(part.bone,current)&&PoseMath::SameRotation(current,part.writtenRotation))
    WriteRotation(part.bone,part.baseRotation);
   part.rotated=false;
  }
 }
 for(auto& shape:mouthContact.faceShapes){
  if(!shape.changed)continue;
  shape.changed=false;
  float weight=0;void* get[]{&shape.index};
  if(Living(shape.renderer)&&Call(SharedMesh,shape.renderer)==shape.mesh&&
     Value(GetBlendWeight,shape.renderer,weight,get)&&std::abs(weight-shape.written)<.01f){
   void* set[]{&shape.index,&shape.base};Call(SetBlendWeight,shape.renderer,set);
  }
 }
 auto restoreToe=[](MouthRuntime::ToeBoneWrite& tw){
  if(!tw.rotated)return;
  PoseMath::Quaternion current{};
  if(Living(tw.bone)&&Rotation(tw.bone,current)&&PoseMath::SameRotation(current,tw.writtenRotation))
   WriteRotation(tw.bone,tw.baseRotation);
  tw.rotated=false;
 };
 restoreToe(mouthContact.toeWriteL);
 restoreToe(mouthContact.toeWriteR);
 restoreToe(mouthContact.footWriteL);
 restoreToe(mouthContact.footWriteR);
 if(!mouthContact.wrote)return;
 PoseMath::Quaternion current{};
 if(Living(mouthContact.jaw)&&Rotation(mouthContact.jaw,current)&&
    PoseMath::SameRotation(current,mouthContact.written))
  WriteRotation(mouthContact.jaw,mouthContact.base);
 mouthContact.wrote=false;
}

void ReleaseMouthFollow(){
 if(mouthContact.submitted){
  if(mouthContact.submitInstance&&mouthContact.submittedSlot)
   mouthContact.submitInstance(nullptr,mouthContact.submittedSlot,0.f,0.f,0.f,nullptr,0);
  else if(mouthContact.submit)
   mouthContact.submit(nullptr,nullptr,0);
 }
 mouthContact.submitted=false;
 mouthContact.submittedSlot=0;
 mouthContact.following=false;
 mouthContact.followRotation={};
}

bool ConnectMouthRenderer(){
 if(mouthContact.submit||mouthContact.submitInstance)return true;
 auto path=(moduleFolder/"../../runtime/efmi/d3d11.dll").lexically_normal();
 auto library=GetModuleHandleW(path.c_str());
 if(!library)return false;
 mouthContact.submit=reinterpret_cast<MouthRuntime::Submit>(GetProcAddress(library,"EaiSubmitMeshFollow"));
 mouthContact.submitInstance=reinterpret_cast<MouthRuntime::SubmitInstance>(GetProcAddress(library,"EaiSubmitMeshFollowInstance"));
 mouthContact.setBaseline=reinterpret_cast<MouthRuntime::SetBaseline>(GetProcAddress(library,"EaiSetMeshFollowBaseline"));
 mouthContact.setCamera=reinterpret_cast<MouthRuntime::SetCamera>(GetProcAddress(library,"EaiSetMeshFollowCamera"));
 mouthContact.getDebug=reinterpret_cast<MouthRuntime::GetDebug>(GetProcAddress(library,"EaiGetMeshFollowDebug"));
 mouthContact.renderCount=reinterpret_cast<MouthRuntime::RenderCount>(GetProcAddress(library,"EaiMeshFollowUpdates"));
 return mouthContact.submit!=nullptr||mouthContact.submitInstance!=nullptr;
}

void RefreshMouthBaseline(){
 const auto now=GetTickCount64();
 if(now<mouthContact.nextBaselineCheck)return;
 mouthContact.nextBaselineCheck=now+250;
 auto live=ExternalMesh::LivePath(mouthContact.bufferFile);
 WIN32_FILE_ATTRIBUTE_DATA info{},original{};
 const bool exists=GetFileAttributesExW(live.c_str(),GetFileExInfoStandard,&info);
 if(!exists&&!mouthContact.baselineSidecar)return;
 if(exists&&mouthContact.baselineSidecar&&!CompareFileTime(&info.ftLastWriteTime,&mouthContact.baselineTime))return;
 try{
  auto bytes=ExternalMesh::Read(exists?live:mouthContact.bufferFile);
  if(exists){
   if(bytes.size()!=mouthContact.followBytes.size()+ExternalMesh::LiveHeaderSize||
      std::memcmp(bytes.data(),ExternalMesh::LiveMagic,sizeof(ExternalMesh::LiveMagic)-1)!=0||
      !GetFileAttributesExW(mouthContact.bufferFile.c_str(),GetFileExInfoStandard,&original))return;
   auto sourceTime=ExternalMesh::Get<FILETIME>(bytes,sizeof(ExternalMesh::LiveMagic)-1);
   if(CompareFileTime(&sourceTime,&original.ftLastWriteTime))return;
   bytes.erase(bytes.begin(),bytes.begin()+ExternalMesh::LiveHeaderSize);
  }
  if(bytes.size()!=mouthContact.followBytes.size())return;
  mouthContact.sourceBytes=std::move(bytes);
  mouthContact.baselineSidecar=exists;
  mouthContact.baselineTime=info.ftLastWriteTime;
  mouthContact.baselineSent=false;
 }catch(const std::exception& e){Log(std::string("Mouth follow baseline: ")+e.what());}
}

bool PublishMouthFollow(PoseMath::Vector3 pivot,PoseMath::Quaternion rotation){
 if(!ConnectMouthRenderer())return false;
 if(groupMainModel&&!mouthContact.submitInstance)return mouthContact.target==MouthContact::Attachment::Mouth;
 auto& bytes=mouthContact.followBytes;
 bytes=mouthContact.sourceBytes;
 for(size_t i=0;i<mouthContact.vertices.size();++i){
  const float weight=mouthContact.rotationWeights[i];
  if(weight<=0)continue;
  const auto offset=mouthContact.vertices[i];
  PoseMath::Vector3 source{ExternalMesh::Get<float>(bytes,offset),ExternalMesh::Get<float>(bytes,offset+4),
                           ExternalMesh::Get<float>(bytes,offset+8)};
  auto point=MouthContact::RotateAttachedVertex(pivot,rotation,source,weight);
  ExternalMesh::Put<float>(bytes,offset,point.x);
  ExternalMesh::Put<float>(bytes,offset+4,point.y);
  ExternalMesh::Put<float>(bytes,offset+8,point.z);
 }
 if(mouthContact.setBaseline&&!mouthContact.baselineSent&&!mouthContact.sourceBytes.empty()){
  mouthContact.baselineSent=mouthContact.setBaseline(mouthContact.bufferFile.c_str(),mouthContact.sourceBytes.data(),
                                                     static_cast<UINT>(mouthContact.sourceBytes.size()))!=FALSE;
 }
 if(mouthContact.setCamera){
  auto cam=Call(CameraMain);auto camT=cam?Call(ComponentTransform,cam):nullptr;
  PoseMath::Vector3 camPos{};
  if(camT&&Value(Position,camT,camPos)&&PoseMath::Finite(camPos))
   mouthContact.setCamera(camPos.x,camPos.y,camPos.z);
 }
 bool ok=false;
 if(mouthContact.submitInstance){
  const uint64_t slotKey=pose.root?static_cast<uint64_t>(reinterpret_cast<uintptr_t>(pose.root)):1ULL;
  PoseMath::Vector3 rootPos{};
  const bool hasPos=pose.root&&Living(pose.root)&&Value(Position,pose.root,rootPos)&&PoseMath::Finite(rootPos);
  const float nanV=std::numeric_limits<float>::quiet_NaN();
  ok=mouthContact.submitInstance(mouthContact.bufferFile.c_str(),slotKey,
                                 hasPos?rootPos.x:nanV,hasPos?rootPos.y:nanV,hasPos?rootPos.z:nanV,
                                 mouthContact.followBytes.data(),
                                 static_cast<UINT>(mouthContact.followBytes.size()))!=FALSE;
  if(ok)mouthContact.submittedSlot=slotKey;
 }else if(mouthContact.submit){
  ok=mouthContact.submit(mouthContact.bufferFile.c_str(),mouthContact.followBytes.data(),
                         static_cast<UINT>(mouthContact.followBytes.size()))!=FALSE;
 }
 if(!ok)return false;
 if(!mouthContact.submitted){
  mouthContact.submittedAt=GetTickCount64();
  mouthContact.renderCountAtSubmit=mouthContact.renderCount?mouthContact.renderCount():0;
 }
 mouthContact.submitted=true;
 return true;
}

void ClearMouthBinding(){
 mouthContact.insertedDuringPlayback=false;
 UpdateMouthAudio(false);
 mouthContact.rootTouching=false;
 ReleaseMouthFollow();
 mouthContact.faceShapes.clear();
 mouthContact.lowerFace.clear();
 mouthContact.lipUp=mouthContact.lipDown=mouthContact.lipLeft=mouthContact.lipRight=nullptr;
 mouthContact.eyeLeft=mouthContact.eyeRight=nullptr;
 mouthContact.handAnchorBones={};
 mouthContact.targetPelvis=nullptr;
 mouthContact.chestLeft=mouthContact.chestRight=mouthContact.chestParent=mouthContact.chestHead=nullptr;
 mouthContact.footL=mouthContact.toeL=mouthContact.calfL=nullptr;
 mouthContact.footR=mouthContact.toeR=mouthContact.calfR=nullptr;
 mouthContact.armpitUpperL=mouthContact.armpitUpperR=mouthContact.armpitSpine=mouthContact.armpitHead=nullptr;
 mouthContact.footActiveSide=0;mouthContact.armpitActiveSide=0;mouthContact.footIsDouble=false;
 mouthContact.lastFootGeom={};mouthContact.lastFootAlert=false;
 mouthContact.toeCurlPhase=0.f;mouthContact.toeCurlL=0.f;mouthContact.toeCurlR=0.f;mouthContact.footSpreadAngle=0.f;
 mouthContact.toeWriteL={};mouthContact.toeWriteR={};mouthContact.footWriteL={};mouthContact.footWriteR={};
 mouthContact.paizuriHasPrev=false;
 mouthContact.paizuriHasBasePrev=false;
 mouthContact.paizuriRubActivity=0.f;
 mouthContact.paizuriPrevBaseDist=0.f;
 mouthContact.paizuriPrevApproachSpeed=0.f;
 mouthContact.paizuriImpactPulse=0.f;
 if(!pose.pins||paizuriTouch.targetRoot==pose.reverse.root)paizuriTouch={};
 mouthContact.pins.reset();
 mouthContact.pelvis=mouthContact.jaw=nullptr;
 mouthContact.lips={};
 mouthContact.sourceLease=mouthContact.targetLease=0;
}

struct AttachmentMesh {
 const EfmiBridge::Mod* mod=nullptr;
 const EfmiBridge::Mesh* mesh=nullptr;
 bool ryu=false,merged=false,ambiguous=false;
 const EfmiBridge::Mesh* root=nullptr;
};

constexpr size_t RyuMat06Start=58146,RyuMat06Count=16272,RyuMat07Count=35874;

bool IsRyuDrawRange(const EfmiBridge::Mesh& mesh,size_t start,size_t count){
 return mesh.resource=="Resource_Component10_VB0"&&mesh.indexResource=="Resource_Component10_IB"&&
        mesh.start==start&&mesh.count==count&&mesh.base==0;
}

AttachmentMesh FindAttachmentMesh(const EfmiBridge::Scan& scan){
 AttachmentMesh result;
 for(const auto& mod:scan.mods)for(const auto& mesh:mod.meshes){
  const auto name=EfmiBridge::Lower(EfmiBridge::MeshLabel(mesh.name));
  const bool merged=name=="component 10 ryu mat06_07";
  const bool ryu=merged||name=="component 10 ryu mat06";
  if(!ryu&&name!="component 9 / dih"&&name!="component 9 / weap")continue;
  if(result.mesh)return {.ambiguous=true};
  result={&mod,&mesh,ryu,merged,false};
 }
 if(result.ryu&&!result.merged&&IsRyuDrawRange(*result.mesh,RyuMat06Start,RyuMat06Count)){
  for(const auto& mesh:result.mod->meshes)
   if(EfmiBridge::Lower(EfmiBridge::MeshLabel(mesh.name))=="component 10 ryu mat07"&&
      IsRyuDrawRange(mesh,RyuMat06Start+RyuMat06Count,RyuMat07Count)){
    result.root=&mesh;
    break;
   }
 }
 return result;
}

std::vector<size_t> AttachmentDrawIndices(const AttachmentMesh& source,size_t vertexCount){
 auto range=*source.mesh;
 if(!source.merged&&!source.root)return ExternalMesh::DrawIndices(*source.mod,range,vertexCount);
 if(vertexCount!=23962||(source.merged&&!IsRyuDrawRange(range,RyuMat06Start,RyuMat06Count+RyuMat07Count)))
  throw std::runtime_error("Unknown Ryu Mat06/Mat07 index layout");
 // Mat06 is the distal material. Mat07 contains the base and continues to the tip.
 range.count=RyuMat06Count;
 auto draw=ExternalMesh::DrawIndices(*source.mod,range,vertexCount);
 range.start+=RyuMat06Count;
 range.count=RyuMat07Count;
 auto root=ExternalMesh::DrawIndices(*source.mod,range,vertexCount);
 const std::set<size_t> distalVertices(draw.begin(),draw.end()),rootVertices(root.begin(),root.end());
 if(distalVertices.size()!=2974||rootVertices.size()!=6854||
    std::any_of(distalVertices.begin(),distalVertices.end(),[&](size_t i){return rootVertices.contains(i);}))
  throw std::runtime_error("Ryu Mat06/Mat07 no longer matches the verified geometry");
 draw.insert(draw.end(),root.begin(),root.end());
 return draw;
}

void ResetAttachmentPlayback(){
 interactionAudio.moanGrace={};interactionAudio.Stop(3);
 RemoveMouthLayer();
 ClearMouthBinding();
 mouthContact.attemptedTarget=0;
}

void PrepareMouthGeometry(){
 mouthContact.rebind=true;
 mouthContact.meshIni.clear();
 mouthContact.meshName.clear();
 mouthContact.rootMeshName.clear();
 mouthContact.bufferFile.clear();
 mouthContact.vertices.clear();
 mouthContact.rotationWeights.clear();
 mouthContact.triangles.clear();
 mouthContact.lipFrameVertices.clear();
 mouthContact.sourceBytes.clear();
 mouthContact.followBytes.clear();
 mouthContact.baselineSidecar=false;
 mouthContact.nextBaselineCheck=0;
 const auto source=FindAttachmentMesh(efmiScan);
 if(source.ambiguous){mouthContact.status="找到多個 DIH 外型，請只保留一個已啟用的外型";return;}
 if(!source.mesh){mouthContact.status="找不到支援的 DIH 外型";return;}
 const auto* selected=source.mod;
 const auto* target=source.mesh;
 try{
  auto& resource=ExternalMesh::PositionResource(*selected,*target);
  auto bufferFile=ExternalMesh::ResourceFile(*selected,resource);
  auto bytes=ExternalMesh::Read(bufferFile);
  if(bytes.size()>8*1024*1024)throw std::runtime_error("DIH follow buffer exceeds 8 MB");
  if(bytes.size()%resource.stride)throw std::runtime_error("Invalid DIH stride");
  if(target->count>300000)throw std::runtime_error("Mesh exceeds the mouth contact triangle budget");
  auto draw=AttachmentDrawIndices(source,bytes.size()/resource.stride);
  if(draw.empty())throw std::runtime_error("Missing attachment geometry");
  const std::set<size_t> indices(draw.begin(),draw.end());
  std::vector<ExternalMesh::Vec> points;
  for(auto i:indices)points.push_back(ExternalMesh::Vertex(bytes,i*resource.stride));
  auto [lo,hi]=std::minmax_element(points.begin(),points.end(),[](auto& a,auto& b){return a[1]<b[1];});
  const float span=(*hi)[1]-(*lo)[1];
  if(span<.015f||span>.6f)throw std::runtime_error("Unsupported DIH model scale");
  const auto center=[&](float y,float window){
   float x=0,z=0,count=0;
   for(auto p:points)if(std::abs(p[1]-y)<=window){x+=p[0];z+=p[2];++count;}
   if(count==0)throw std::runtime_error("Missing DIH cross section");
   return PoseMath::Vector3{x/count,y,z/count};
  };
  auto base=center((*hi)[1],span*.06f),tip=center((*lo)[1],span*.06f);
  mouthContact.geometry={base,tip};
  for(auto index:indices)mouthContact.vertices.push_back(index*resource.stride);
  for(const auto& p:points)mouthContact.rotationWeights.push_back(MouthContact::RootRotationWeight(((*hi)[1]-p[1])/span,source.ryu?span:0.f));
  for(auto index:draw){
   const auto it=std::lower_bound(mouthContact.vertices.begin(),mouthContact.vertices.end(),index*resource.stride);
   mouthContact.triangles.push_back(static_cast<size_t>(it-mouthContact.vertices.begin()));
  }
  mouthContact.lipFrameVertices.resize(mouthContact.vertices.size());
  mouthContact.bufferFile=std::move(bufferFile);
  mouthContact.sourceBytes=std::move(bytes);
  mouthContact.followBytes.resize(mouthContact.sourceBytes.size());
  mouthContact.meshIni=selected->file;
  mouthContact.meshName=target->name;
  if(source.root)mouthContact.rootMeshName=source.root->name;
  mouthContact.status="等待男管理員播放配對動畫";
  if(source.ryu)Log("Ryu attachment: vertices="+std::to_string(indices.size())+
    " length_cm="+std::to_string(MouthContact::Length(MouthContact::Subtract(tip,base))*100.f));
 }catch(const std::exception& e){
  mouthContact.status="無法從 DIH 網格建立接觸範圍";
  Log(std::string("Mouth contact geometry: ")+e.what());
 }
}

PoseMath::Vector3 MouthTransformPoint(const ReferenceMatrix& matrix,PoseMath::Vector3 p){
 auto& m=matrix.m;
 return {m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12],
         m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13],
         m[2]*p.x+m[6]*p.y+m[10]*p.z+m[14]};
}

bool MouthInverseBind(Pins& pins,void* pelvis,ReferenceMatrix& result,void* modelGo=nullptr){
 void* targetModel=modelGo?modelGo:pose.model;
 if(!Living(targetModel)||!skinnedRenderer.type_object||!methods[BindPoses].resolved.method_info)return false;
 bool inactive=true;void* args[]{skinnedRenderer.type_object,&inactive};
 auto renderers=pins.Keep(Call(Components,targetModel,args));
 int dim=0,count=0;void* lengthArgs[]{&dim};
 if(!renderers||!Value(Length,renderers,count,lengthArgs)||count<1||count>256)return false;
 float best=.45f;
 for(int i=0;i<count;++i){
  void* item[]{&i};auto renderer=pins.Keep(Call(Item,renderers,item));
  auto mesh=renderer?pins.Keep(Call(SharedMesh,renderer)):nullptr;
  auto palette=renderer?pins.Keep(Call(MeshBones,renderer)):nullptr;
  auto bind=mesh?pins.Keep(Call(BindPoses,mesh)):nullptr;
  int n=0,m=0;
  if(!palette||!bind||!Value(Length,palette,n,lengthArgs)||!Value(Length,bind,m,lengthArgs)||n!=m||n<1||n>1200)continue;
  for(int j=0;j<n;++j){
   void* index[]{&j};
   if(Call(Item,palette,index)!=pelvis)continue;
   ReferenceMatrix matrix{};
   if(!Value(Item,bind,matrix,index))break;
   // EFMI's saved VB0 positions are already in the renderer's bind space.
   auto a=MouthTransformPoint(matrix,mouthContact.geometry.base);
   auto b=MouthTransformPoint(matrix,mouthContact.geometry.tip);
   float distance=MouthContact::Length(a),span=MouthContact::Length(MouthContact::Subtract(b,a));
   if(distance<best&&span>.01f&&span<.65f){result=matrix;best=distance;}
   break;
  }
 }
 return best<.45f;
}

void BindMouthShapes(Pins& pins){
 if(!skinnedRenderer.type_object||!methods[MeshBlendCount].resolved.method_info||
    !methods[MeshBlendName].resolved.method_info||!methods[GetBlendWeight].resolved.method_info||
    !methods[SetBlendWeight].resolved.method_info)return;
 bool inactive=true;void* args[]{skinnedRenderer.type_object,&inactive};
 auto array=pins.Keep(Call(Components,pose.targetModel,args));
 int dimension=0,count=0;void* lengthArgs[]{&dimension};
 if(!array||!Value(Length,array,count,lengthArgs)||count<1||count>256)return;
 for(int i=0;i<count;++i){
  void* item[]{&i};auto renderer=pins.Keep(Call(Item,array,item));
  auto mesh=renderer?pins.Keep(Call(SharedMesh,renderer)):nullptr;
  int shapes=0;
  if(!mesh||!Value(MeshBlendCount,mesh,shapes)||shapes<1||shapes>512)continue;
  int best=-1,priority=0;
  for(int j=0;j<shapes;++j){
   void* index[]{&j};char buffer[192]{};
   auto name=Call(MeshBlendName,mesh,index);
   if(!name)continue;
   runtime->copy_managed_string(runtime->context,name,buffer,sizeof(buffer));
   auto key=EfmiBridge::Lower(buffer);
   std::erase_if(key,[](char c){return c=='_'||c=='-'||c=='.'||c==' ';});
   int rank=key=="jawopen"||key=="facsjawopen"?3:key=="mouthopen"||key=="moutha"||key=="lipopen"?2:key=="visemeaa"||key=="visemea"?1:0;
   if(rank>priority){best=j;priority=rank;}
  }
  if(best>=0)mouthContact.faceShapes.push_back({renderer,mesh,best});
 }
}
bool FindChestAnchorBones(const std::string& identity,const std::vector<Pose::FullBone>& bones,Pins& pins,
                          void*& outLeft,void*& outRight,void*& outParent,void*& outHead){
 outLeft=outRight=outParent=outHead=nullptr;
 const auto findExact=[&](std::string_view name)->void*{
  if(name.empty())return nullptr;
  for(const auto& bone:bones)if(bone.info.name==name)return bone.bone;
  return nullptr;
 };
 const auto findLower=[&](std::string_view lowerName)->void*{
  if(lowerName.empty())return nullptr;
  for(const auto& bone:bones)if(EfmiBridge::Lower(bone.info.name)==lowerName)return bone.bone;
  return nullptr;
 };
 const auto& p=BreastProfileFor(identity);
 void* right=findExact(p.value("right",std::string{}));
 void* left=findExact(p.value("left",std::string{}));
 if(!right||!left){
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
  for(auto& pair:pairs){
   right=findExact(pair[0]);left=findExact(pair[1]);
   if(right&&left)break;
  }
 }
 void* parent=right?pins.Keep(Call(Parent,right)):nullptr;
 if(!right||!left){
  // Fallback to clavicles + upper spine on models without dedicated breast joints.
  left=findLower("bip001_l_clavicle");
  right=findLower("bip001_r_clavicle");
  parent=findLower("bip001_spine2");
  if(!parent)parent=findLower("bip001_spine1");
 }
 void* head=findLower("bip001_head");
 if(!left||!right||!Living(parent)||!head)return false;
 outLeft=pins.Keep(left);
 outRight=pins.Keep(right);
 outParent=parent;
 outHead=pins.Keep(head);
 return Living(outLeft)&&Living(outRight)&&Living(outParent)&&Living(outHead);
}

bool BindMouth(){
 using namespace MouthContact;
 auto pins=std::make_unique<Pins>();
 int budget=1400;
 auto pelvis=BreastFind(pose.root,"Bip001_Pelvis",*pins,budget);
 if(!pelvis||!MouthInverseBind(*pins,pelvis,mouthContact.inverseBind)){
  mouthContact.status="找不到男管理員骨盆綁定";
  return false;
 }
 std::vector<Pose::FullBone> bones;
 if(!WalkBones(pose.reverse.root,1,*pins,bones))return false;
 const auto finish=[&]{
  mouthContact.pelvis=pelvis;
  mouthContact.sourceLease=pose.lease;
  mouthContact.targetLease=pose.reverse.lease;
  mouthContact.pins=std::move(pins);
 };
 using enum Attachment;
 if(mouthContact.target!=Mouth){
  const auto findUnique=[&](std::string_view name)->void*{
   void* result=nullptr;
   for(const auto& bone:bones)if(bone.info.name==name){
    if(result&&result!=bone.bone)return nullptr;
    result=bone.bone;
   }
   return result;
  };
  if(mouthContact.target==Pelvis){
   auto hips=findUnique("Bip001_Pelvis"),left=findUnique("Bip001_L_Thigh"),
        right=findUnique("Bip001_R_Thigh"),spine=findUnique("Bip001_Spine");
   Vector3 leftPosition{},rightPosition{},spinePosition{},anchor{};
   AttachmentAxes axes{};
   ReferenceMatrix inverse{};
   PoseMath::Quaternion bodyRotation{};
   if(!hips||!left||!right||!spine||!Value(WorldToLocal,hips,inverse)||
      !Value(Position,left,leftPosition)||!Value(Position,right,rightPosition)||
      !Value(Position,spine,spinePosition)||!Value(WorldRotation,pose.reverse.root,bodyRotation)||
      !PoseMath::Normalize(bodyRotation)||!PelvicAnchor(leftPosition,rightPosition,spinePosition,
       PoseMath::Rotate(bodyRotation,{0,0,1}),anchor,&axes)){
    mouthContact.status="互動角色缺少骨盆定位所需的骨架";
    return false;
   }
   mouthContact.pelvicAnchorLocal=MouthTransformPoint(inverse,anchor);
   const auto localAxis=[&](Vector3 axis){
    return Subtract(MouthTransformPoint(inverse,Add(anchor,axis)),mouthContact.pelvicAnchorLocal);
   };
   mouthContact.pelvicAxesLocal={localAxis(axes.right),localAxis(axes.up),localAxis(axes.forward)};
   if(!Finite(mouthContact.pelvicAnchorLocal)||!Finite(mouthContact.pelvicAxesLocal.right)||
      !Finite(mouthContact.pelvicAxesLocal.up)||!Finite(mouthContact.pelvicAxesLocal.forward)){
    mouthContact.status="吸附目標骨架姿勢已失效";
    return false;
   }
   mouthContact.targetPelvis=hips;
  }else if(mouthContact.target==Chest){
   const std::string targetId=Living(pose.targetModel)?Presets::Identity(ObjectName(pose.targetModel)):workflow.draft.target;
   if(!FindChestAnchorBones(targetId,bones,*pins,mouthContact.chestLeft,mouthContact.chestRight,
                            mouthContact.chestParent,mouthContact.chestHead)){
    mouthContact.status="互動角色缺少胸部定位所需的骨架";
    return false;
   }
  }else if(mouthContact.target==Foot){
   const auto findLower=[&](std::string_view lowerName)->void*{
    for(const auto& bone:bones)if(EfmiBridge::Lower(bone.info.name)==lowerName)return bone.bone;
    return nullptr;
   };
   mouthContact.footL=findLower("bip001_l_foot");
   mouthContact.toeL=findLower("bip001_l_toe0");
   mouthContact.calfL=findLower("bip001_l_calf");
   mouthContact.footR=findLower("bip001_r_foot");
   mouthContact.toeR=findLower("bip001_r_toe0");
   mouthContact.calfR=findLower("bip001_r_calf");
   if(!(mouthContact.footL&&mouthContact.toeL)&&!(mouthContact.footR&&mouthContact.toeR)){
    mouthContact.status="互動角色缺少足部定位所需的骨架";
    return false;
   }
  }else if(mouthContact.target==Armpit){
   const auto findLower=[&](std::string_view lowerName)->void*{
    for(const auto& bone:bones)if(EfmiBridge::Lower(bone.info.name)==lowerName)return bone.bone;
    return nullptr;
   };
   mouthContact.armpitUpperL=findLower("bip001_l_upperarm");
   mouthContact.armpitUpperR=findLower("bip001_r_upperarm");
   mouthContact.armpitSpine=findLower("bip001_spine2");
   if(!mouthContact.armpitSpine)mouthContact.armpitSpine=findLower("bip001_spine1");
   mouthContact.armpitHead=findLower("bip001_head");
   if(!mouthContact.armpitUpperL||!mouthContact.armpitUpperR||!mouthContact.armpitSpine||!mouthContact.armpitHead){
    mouthContact.status="互動角色缺少腋部定位所需的骨架";
    return false;
   }
  }else{
   const bool left=mouthContact.target==LeftHand;
   mouthContact.handAnchorBones={findUnique(left?"Bip001_L_Hand":"Bip001_R_Hand"),
                                 findUnique(left?"Bip001_L_Finger2":"Bip001_R_Finger2"),
                                 findUnique(left?"Bip001_L_Finger1":"Bip001_R_Finger1"),
                                 findUnique(left?"Bip001_L_Finger4":"Bip001_R_Finger4")};
   if(!mouthContact.handAnchorBones[0]||!mouthContact.handAnchorBones[1]){
    mouthContact.status=left?"互動角色缺少左手掌骨架":"互動角色缺少右手掌骨架";
    return false;
   }
  }
  Log("Attachment binding: "+std::string(AttachmentKey(mouthContact.target)));
  finish();
  return true;
 }
 {
  const std::string targetId=Living(pose.targetModel)?Presets::Identity(ObjectName(pose.targetModel)):workflow.draft.target;
  FindChestAnchorBones(targetId,bones,*pins,mouthContact.chestLeft,mouthContact.chestRight,
                       mouthContact.chestParent,mouthContact.chestHead);
 }
 void* jaw=nullptr;
 std::set<void*> lower;
 for(auto& bone:bones){
  auto name=EfmiBridge::Lower(bone.info.name);
  if((name.starts_with("lip")&&name.ends_with("joint")&&name.find("dn")!=name.npos)||
     name=="facemdjawdnjoint"||name=="facemdtoothdnjoint")lower.insert(bone.bone);
  if(name=="lipmupjoint")mouthContact.lipUp=bone.bone;
  if(name=="lipmdnjoint")mouthContact.lipDown=bone.bone;
  if(name=="liplup1joint")mouthContact.lipLeft=bone.bone;
  if(name=="liprup1joint")mouthContact.lipRight=bone.bone;
  if(name=="eyelfjoint")mouthContact.eyeLeft=bone.bone;
  if(name=="eyertjoint")mouthContact.eyeRight=bone.bone;
  std::erase_if(name,[](char c){return c=='_'||c=='-'||c==' ';});
  if(name=="jawjoint"){jaw=bone.bone;continue;}
  if(!jaw&&(name=="bip001jaw"||name=="jaw"||name=="jawjnt"||name=="jaw0skinjnt"||
            name=="mandible"||name=="lowerjaw"||name=="jawbone"))jaw=bone.bone;
 }
 Vector3 head{},neck{};
 PoseMath::Quaternion headRotation{},bodyRotation{};
 auto neckBone=pins->Keep(Call(Parent,pose.targetHead));
 if(!neckBone||!Value(Position,neckBone,neck)||!Value(Position,pose.targetHead,head)||
    !Value(WorldRotation,pose.targetHead,headRotation)||
    !Value(WorldRotation,pose.reverse.root,bodyRotation)||!PoseMath::Normalize(headRotation)||
    !PoseMath::Normalize(bodyRotation)){mouthContact.status="無法定位嘴部感應範圍";return false;}
 auto up=Subtract(head,neck);
 if(!Normalize(up))return false;
 auto bodyForward=PoseMath::Rotate(bodyRotation,{0,0,1});
 const bool hasPivot=Living(jaw);
 auto out=Subtract(bodyForward,Scale(up,Dot(bodyForward,up)));
 if(!Normalize(out))return false;
 auto right=Cross(up,out);
 if(!Normalize(right))return false;
 auto inverse=PoseMath::Inverse(headRotation);
 auto center=Subtract(Scale(out,.09f),Scale(up,.045f));
 mouthContact.mouthOffset=PoseMath::Rotate(inverse,center);
 mouthContact.mouthRight=PoseMath::Rotate(inverse,right);
 mouthContact.mouthUp=PoseMath::Rotate(inverse,up);
 mouthContact.mouthOut=PoseMath::Rotate(inverse,out);
 if(hasPivot)for(auto bone:lower){
  if(bone==jaw)continue;
  auto parent=pins->Keep(Call(Parent,bone));
  if(!Living(parent))continue;
  bool followsHinge=false;
  auto ancestor=parent;
  for(int i=0;ancestor&&i<48;++i){
   if(ancestor==jaw||lower.contains(ancestor)){followsHinge=true;break;}
   ancestor=Call(Parent,ancestor);
  }
  if(!followsHinge)mouthContact.lowerFace.push_back({bone,parent});
 }
 BindMouthShapes(*pins);
 Log("Mouth binding: actor="+Presets::Identity(ObjectName(pose.targetModel))+
     " shapes="+std::to_string(mouthContact.faceShapes.size())+
     " jaw="+(hasPivot?ObjectName(jaw):std::string("none"))+
     " lip_reference="+std::to_string(mouthContact.lipUp&&mouthContact.lipDown)+
     " hinge_followers="+std::to_string(mouthContact.lowerFace.size()));
 mouthContact.jaw=hasPivot?jaw:nullptr;
 finish();
 return true;
}

bool UpdateMouthEntrance(MouthContact::Entrance& entrance,PoseMath::Vector3 head){
 using namespace MouthContact;
 Vector3 upper{},lower{},left{},right{};
 if(!mouthContact.lipUp||!mouthContact.lipDown||
    !Value(Position,mouthContact.lipUp,upper)||!Value(Position,mouthContact.lipDown,lower)||
    !Finite(upper)||!Finite(lower))return false;
 auto center=PoseMath::Lerp(upper,lower,.5f);
 if(MouthContact::Length(Subtract(center,head))>.25f)return false;
 entrance.center=center;
 entrance.gap=std::max(0.f,Dot(Subtract(upper,lower),entrance.up));
 if(!mouthContact.eyeLeft||!mouthContact.eyeRight||
    !Value(Position,mouthContact.eyeLeft,left)||!Value(Position,mouthContact.eyeRight,right))return true;
 auto lateral=Subtract(right,left),up=Subtract(PoseMath::Lerp(left,right,.5f),center);
 Vector3 lipLeft{},lipRight{};
 if(mouthContact.lipLeft&&mouthContact.lipRight&&
    Value(Position,mouthContact.lipLeft,lipLeft)&&Value(Position,mouthContact.lipRight,lipRight)){
  const auto lipLine=Subtract(lipRight,lipLeft);
  const auto width=MouthContact::Length(lipLine);
  if(width>.015f&&width<.055f){
   lateral=Scale(lipLine,1/width);
   entrance.width=std::clamp(width*.5f,.009f,.023f);
   const auto sideCorrection=Dot(Subtract(PoseMath::Lerp(lipLeft,lipRight,.5f),center),lateral);
   entrance.center=Add(center,Scale(lateral,std::clamp(sideCorrection,-.006f,.006f)));
  }
 }
 if(!Normalize(lateral))return true;
 up=Subtract(up,Scale(lateral,Dot(up,lateral)));
 if(!Normalize(up))return true;
 auto outward=Cross(lateral,up);
 if(!Normalize(outward))return true;
 if(Dot(outward,Subtract(center,head))<0){outward=Scale(outward,-1);lateral=Scale(lateral,-1);}
 entrance.right=lateral;entrance.up=up;entrance.outward=outward;
 entrance.gap=std::max(0.f,Dot(Subtract(upper,lower),up));
 return true;
}

bool ReadPalmAnchor(const std::array<void*,4>& bones,bool left,const MouthContact::AttachmentOffset& offset,
                    PoseMath::Vector3& anchor){
 using namespace MouthContact;
 const auto [hand,middle,index,little]=bones;
 Vector3 wristPosition{},middlePosition{};
 if(!Living(hand)||!Living(middle)||!Value(Position,hand,wristPosition)||!Value(Position,middle,middlePosition))return false;
 anchor=PalmAnchor(wristPosition,middlePosition);
 if(offset==AttachmentOffset{})return Finite(anchor);
 AttachmentAxes axes{};
 Vector3 indexPosition{},littlePosition{};
 if(!Living(index)||!Living(little)||!Value(Position,index,indexPosition)||!Value(Position,little,littlePosition)||
    !PalmAxes(wristPosition,middlePosition,indexPosition,littlePosition,left,axes)){
  PoseMath::Quaternion rotation{};
  if(!Value(WorldRotation,hand,rotation)||!PoseMath::Normalize(rotation))return false;
  axes={PoseMath::Rotate(rotation,{1,0,0}),PoseMath::Rotate(rotation,{0,1,0}),PoseMath::Rotate(rotation,{0,0,1})};
 }
 anchor=OffsetAnchor(anchor,axes,offset);
 return Finite(anchor);
}

bool BindAttachmentMarkerTo(AttachmentMarkerState& marker,const std::string& identity,ULONGLONG now){
 using enum MouthContact::Attachment;
 const bool playingRole=pose.pins&&selectedIdentity==identity&&Living(pose.reverse.root);
 if(marker.identity==identity&&marker.pins&&Living(marker.root)&&
    (!playingRole||pose.reverse.root==marker.root))return true;
 if(marker.identity!=identity)marker.retryAt=0;
 marker.identity=identity;
 marker.pins.reset();marker.root=nullptr;marker.bones={};
 if(now<marker.retryAt)return false;
 marker.retryAt=now+500;
 Pins scan;
 int matches=0;
 void* root=nullptr;
 if(playingRole){root=pose.reverse.root;matches=1;}
 else EachPartner(scan,[&](void*,void* model,int){
  if(Presets::Identity(ObjectName(model))!=identity)return;
  root=scan.Keep(Call(GoTransform,model));
  ++matches;
 });
 if(matches!=1||!Living(root))return false;
 std::vector<Pose::FullBone> hierarchy;
 if(!WalkBones(root,1,scan,hierarchy))return false;
 auto pins=std::make_unique<Pins>();
 const auto find=[&](std::string_view name)->void*{
  void* found=nullptr;
  for(const auto& bone:hierarchy)if(EfmiBridge::Lower(bone.info.name)==name){
   if(found&&found!=bone.bone)return nullptr;
   found=bone.bone;
  }
  return found?pins->Keep(found):nullptr;
 };
 auto& b=marker.bones;
 if(marker.target==Mouth)
  b={find("bip001_head"),find("bip001_neck"),find("lipmupjoint"),find("lipmdnjoint"),nullptr,nullptr};
 else if(marker.target==Pelvis)
  b={find("bip001_l_thigh"),find("bip001_r_thigh"),find("bip001_spine"),nullptr,nullptr,nullptr};
 else if(marker.target==Chest){
  void* cl=nullptr,*cr=nullptr,*cp=nullptr,*ch=nullptr;
  if(FindChestAnchorBones(identity,hierarchy,*pins,cl,cr,cp,ch))b={cl,cr,cp,ch,nullptr,nullptr};
 }else if(marker.target==Foot){
  b={find("bip001_l_foot"),find("bip001_l_toe0"),find("bip001_l_calf"),
     find("bip001_r_foot"),find("bip001_r_toe0"),find("bip001_r_calf")};
 }else if(marker.target==Armpit){
  void* sp=find("bip001_spine2");
  if(!sp)sp=find("bip001_spine1");
  b={find("bip001_l_upperarm"),find("bip001_r_upperarm"),sp,find("bip001_head"),nullptr,nullptr};
 }else {
  const std::string side=marker.target==LeftHand?"bip001_l_":"bip001_r_";
  b={find(side+"hand"),find(side+"finger2"),find(side+"finger1"),find(side+"finger4"),nullptr,nullptr};
 }
 marker.root=pins->Keep(root);
 marker.pins=std::move(pins);
 return Living(marker.root);
}
bool BindAttachmentMarker(const std::string& identity,ULONGLONG now){
 return BindAttachmentMarkerTo(attachmentMarker,identity,now);
}

bool ReadAttachmentMarkerWorld(ULONGLONG now,PoseMath::Vector3& point){
 using namespace MouthContact;
 using enum Attachment;
 const auto target=attachmentMarker.target;
 if(target==Off||!BindAttachmentMarker(workflow.draft.target,now))return false;
 const auto& b=attachmentMarker.bones;
 const auto settings=AttachmentSettings(workflow.draft);
 const auto& offset=settings.offsets[static_cast<size_t>(target)-1];
 if(target==LeftHand||target==RightHand)return ReadPalmAnchor({b[0],b[1],b[2],b[3]},target==LeftHand,offset,point);
 if(target==Foot){
  Vector3 fl{},tl{},cl{},fr{},tr{},cr{};
  PoseMath::Quaternion rl{},rr{};
  const bool hasL=Living(b[0])&&Living(b[1])&&Value(Position,b[0],fl)&&Value(Position,b[1],tl);
  const bool hasCL=hasL&&Living(b[2])&&Value(Position,b[2],cl);
  const bool hasRL=hasL&&Value(WorldRotation,b[0],rl)&&PoseMath::Normalize(rl);
  const bool hasR=Living(b[3])&&Living(b[4])&&Value(Position,b[3],fr)&&Value(Position,b[4],tr);
  const bool hasCR=hasR&&Living(b[5])&&Value(Position,b[5],cr);
  const bool hasRR=hasR&&Value(WorldRotation,b[3],rr)&&PoseMath::Normalize(rr);
  FootGeometry geom{};
  if(!BuildFootGeometry(hasL,fl,tl,hasCL,cl,hasR,fr,tr,hasCR,cr,false,{},mouthContact.footActiveSide,
                        settings.footMode,offset,settings.footClearanceCm*0.01f,geom,settings.footRotDeg,
                        hasRL,rl,hasRR,rr,settings.footDoubleOffsetCm))return false;
  point=geom.anchor;
  return Finite(point);
 }
 Vector3 a{},c{},d{};
 PoseMath::Quaternion body{};
 if(!Value(WorldRotation,attachmentMarker.root,body)||!PoseMath::Normalize(body)||
    !Living(b[0])||!Living(b[1])||!Value(Position,b[0],a)||!Value(Position,b[1],c))return false;
 auto forward=PoseMath::Rotate(body,{0,0,1});
 AttachmentAxes axes{};
 if(target==Pelvis){
  if(!Living(b[2])||!Value(Position,b[2],d)||!PelvicAnchor(a,c,d,forward,point,&axes))return false;
 }else if(target==Chest){
  Vector3 headPos{};
  if(!Living(b[2])||!Living(b[3])||!Value(Position,b[2],d)||!Value(Position,b[3],headPos)||
     !ChestAnchor(a,c,d,headPos,forward,point,&axes))return false;
 }else if(target==Armpit){
  Vector3 headPos{};
  if(!Living(b[2])||!Living(b[3])||!Value(Position,b[2],d)||!Value(Position,b[3],headPos)||
     !ArmpitAnchor(a,c,d,headPos,forward,false,{},mouthContact.armpitActiveSide,point,&axes))return false;
 }else{
  auto up=Subtract(a,c);
  if(!Normalize(up))return false;
  forward=Subtract(forward,Scale(up,Dot(forward,up)));
  if(!Normalize(forward))return false;
  axes={Cross(up,forward),up,forward};
  point=Add(a,Subtract(Scale(forward,.09f),Scale(up,.045f)));
  Vector3 upper{},lower{};
  if(Living(b[2])&&Living(b[3])&&Value(Position,b[2],upper)&&Value(Position,b[3],lower)&&
     MouthContact::Length(Subtract(PoseMath::Lerp(upper,lower,.5f),a))<=.25f)point=PoseMath::Lerp(upper,lower,.5f);
 }
 point=OffsetAnchor(point,axes,offset);
 return Finite(point);
}

MouthContact::FootPlanePreview ProjectFootPlanePreview(const MouthContact::FootGeometry& geom,float clearanceMeters,bool alert,void* camera){
 using namespace MouthContact;
 FootPlanePreview out{};
 if(!geom.valid||!camera||!methods[WorldToViewportPoint].resolved.method_info)return out;
 auto proj=[&](Vector3 world)->FootPlanePreview::Pt{
  Vector3 scr{};void* args[]{&world};
  if(Value(WorldToViewportPoint,camera,scr,args)&&Finite(scr)&&scr.z>0.01f&&
     scr.x>=-0.35f&&scr.x<=1.35f&&scr.y>=-0.35f&&scr.y<=1.35f){
   return {scr.x,scr.y,true};
  }
  return {};
 };
 const float clearM=std::clamp(std::isfinite(clearanceMeters)?clearanceMeters:0.042f,
                               FootClearanceMinCm*0.01f,FootClearanceMaxCm*0.01f);
 const Vector3 segVec=Subtract(geom.toe,geom.heel);
 const float segLen=MouthContact::Length(segVec);
 const Vector3 up=segLen>1e-4f?Scale(segVec,1.f/segLen):geom.axes.up;
 const Vector3 right=geom.axes.right;
 const Vector3 fwd=geom.axes.forward;
 out.isDouble=geom.isDouble;
 out.activeAlert=alert;
 if(!geom.isDouble){
  // Single-foot impenetrable sole clearance plane at (boneMid + fwd * clearM)
  const Vector3 pHeel=Add(Add(geom.heel,Scale(fwd,clearM)),Scale(up,-0.012f));
  const Vector3 pToe=Add(Add(geom.toe,Scale(fwd,clearM)),Scale(up,0.012f));
  constexpr float halfW=0.065f;
  const Vector3 c0=Add(pHeel,Scale(right,-halfW));
  const Vector3 c1=Add(pHeel,Scale(right, halfW));
  const Vector3 c2=Add(pToe, Scale(right, halfW));
  const Vector3 c3=Add(pToe, Scale(right,-halfW));
  out.quads[0]={proj(c0),proj(c1),proj(c2),proj(c3)};
  if(out.quads[0][0].ok&&out.quads[0][1].ok&&out.quads[0][2].ok&&out.quads[0][3].ok){
   out.quadCount=1;
   out.valid=true;
  }
  int g=0;
  for(float t:{0.25f,0.50f,0.75f}){
   out.grids[g++]={proj(PoseMath::Lerp(c0,c3,t)),proj(PoseMath::Lerp(c1,c2,t))};
  }
  out.grids[g++]={proj(PoseMath::Lerp(c0,c1,0.5f)),proj(PoseMath::Lerp(c3,c2,0.5f))};
  out.gridCount=g;
  out.center=proj(geom.anchor);
  out.boneCenter=proj(geom.boneMid);
  out.arrowTip=proj(Add(geom.anchor,Scale(fwd,0.065f)));
  out.axisStart=proj(pHeel);
  out.axisEnd=proj(pToe);
  if(out.center.ok)out.valid=true;
 }else{
  // Double-foot channel: two parallel sole clearance walls at +/- (max(0, clearM) * 0.725f) + central heel->toe axis.
  const float halfGap=std::max(0.015f,std::max(0.f,clearM)*0.725f);
  const Vector3 pHeel=Add(geom.heel,Scale(up,-0.025f));
  const Vector3 pToe=Add(geom.toe,Scale(up,0.035f));
  constexpr float halfD=0.048f;
  int qIdx=0,g=0;
  for(float s:{-1.f,1.f}){
   const Vector3 off=Scale(right,s*halfGap);
   const Vector3 w0=Add(Add(pHeel,off),Scale(fwd,-halfD));
   const Vector3 w1=Add(Add(pHeel,off),Scale(fwd, halfD));
   const Vector3 w2=Add(Add(pToe, off),Scale(fwd, halfD));
   const Vector3 w3=Add(Add(pToe, off),Scale(fwd,-halfD));
   out.quads[qIdx]={proj(w0),proj(w1),proj(w2),proj(w3)};
   if(out.quads[qIdx][0].ok&&out.quads[qIdx][1].ok&&out.quads[qIdx][2].ok&&out.quads[qIdx][3].ok){
    ++qIdx;
    out.valid=true;
   }
   out.grids[g++]={proj(PoseMath::Lerp(w0,w3,0.5f)),proj(PoseMath::Lerp(w1,w2,0.5f))};
   out.grids[g++]={proj(PoseMath::Lerp(w0,w1,0.5f)),proj(PoseMath::Lerp(w3,w2,0.5f))};
  }
  out.quadCount=qIdx;
  // Width crossbar between left and right wall centers
  out.grids[g++]={proj(Add(geom.anchor,Scale(right,-halfGap))),proj(Add(geom.anchor,Scale(right,halfGap)))};
  out.gridCount=g;
  out.center=proj(geom.anchor);
  out.axisStart=proj(geom.heel);
  out.axisEnd=proj(geom.toe);
  if(out.axisStart.ok&&out.axisEnd.ok)out.valid=true;
 }
 return out;
}

void PumpAttachmentMarker(){
 auto& marker=attachmentMarker;
 const auto now=GetTickCount64();
 const bool markerVisible=MouthContact::AttachmentMarkerVisible(now,marker.expires);
 if(!markerVisible){
  if(marker.target!=MouthContact::Attachment::Off)marker=AttachmentMarkerState{};
 }
 marker.screen.reset();
 void* camera=methods[WorldToViewportPoint].resolved.method_info?Call(CameraMain):nullptr;
 if(markerVisible&&camera){
  PoseMath::Vector3 point{},screen{};
  bool hasPoint=false;
  if(marker.world){point=*marker.world;hasPoint=true;}
  else hasPoint=ReadAttachmentMarkerWorld(now,point);
  if(hasPoint){
   void* args[]{&point};
   if(Value(WorldToViewportPoint,camera,screen,args)&&PoseMath::Finite(screen)&&
      screen.z>0&&screen.x>=0&&screen.x<=1&&screen.y>=0&&screen.y<=1)marker.screen=screen;
  }
 }
 // 3D Foot Anti-Clipping Plane Preview: active whenever pinned OR during the 5s window after tuning Foot settings.
 const bool showFootPreview=mouthContact.footPreviewPinned||
  (markerVisible&&marker.target==MouthContact::Attachment::Foot);
 if(!showFootPreview||!camera){
  InteractionPanel::ClearFootPlanePreview();
  return;
 }
 const auto settings=AttachmentSettings(workflow.draft);
 MouthContact::FootGeometry previewGeom{};
 bool previewAlert=false;
 float previewClearM=settings.footClearanceCm*0.01f;
 if(pose.pins&&mouthContact.target==MouthContact::Attachment::Foot&&mouthContact.lastFootGeom.valid&&EditsPlayingAttachment()){
  previewGeom=mouthContact.lastFootGeom;
  previewAlert=mouthContact.lastFootAlert;
  previewClearM=mouthContact.footClearanceCm*0.01f;
 }else{
  footPreviewMarker.target=MouthContact::Attachment::Foot;
  if(BindAttachmentMarkerTo(footPreviewMarker,workflow.draft.target,now)){
   const auto& b=footPreviewMarker.bones;
   PoseMath::Vector3 fl{},tl{},cl{},fr{},tr{},cr{};
   PoseMath::Quaternion rl{},rr{};
   const bool hasL=Living(b[0])&&Living(b[1])&&Value(Position,b[0],fl)&&Value(Position,b[1],tl);
   const bool hasCL=hasL&&Living(b[2])&&Value(Position,b[2],cl);
   const bool hasRL=hasL&&Value(WorldRotation,b[0],rl)&&PoseMath::Normalize(rl);
   const bool hasR=Living(b[3])&&Living(b[4])&&Value(Position,b[3],fr)&&Value(Position,b[4],tr);
   const bool hasCR=hasR&&Living(b[5])&&Value(Position,b[5],cr);
   const bool hasRR=hasR&&Value(WorldRotation,b[3],rr)&&PoseMath::Normalize(rr);
   const auto& footOff=settings.offsets[static_cast<size_t>(MouthContact::Attachment::Foot)-1];
   MouthContact::BuildFootGeometry(hasL,fl,tl,hasCL,cl,hasR,fr,tr,hasCR,cr,false,{},
                                   mouthContact.footActiveSide,settings.footMode,footOff,previewClearM,previewGeom,settings.footRotDeg,
                                   hasRL,rl,hasRR,rr,settings.footDoubleOffsetCm);
  }
 }
 if(previewGeom.valid){
  const auto preview=ProjectFootPlanePreview(previewGeom,previewClearM,previewAlert,camera);
  if(preview.valid)InteractionPanel::UpdateFootPlanePreview(preview);
  else InteractionPanel::ClearFootPlanePreview();
 }else{
  InteractionPanel::ClearFootPlanePreview();
 }
}

void ApplyLowerFaceHinge(PoseMath::Vector3 pivot,PoseMath::Quaternion worldDelta){
 for(auto& part:mouthContact.lowerFace){
  ReferenceMatrix parentInverse{};
  PoseMath::Vector3 worldPosition{};
  PoseMath::Quaternion parentRotation{};
  if(!Living(part.bone)||!Living(part.parent)||
     !Value(WorldToLocal,part.parent,parentInverse)||!Value(WorldRotation,part.parent,parentRotation)||
     !PoseMath::Normalize(parentRotation)||!Value(Position,part.bone,worldPosition)||
     !Value(LocalPosition,part.bone,part.basePosition)||!Rotation(part.bone,part.baseRotation))continue;
  part.writtenPosition=MouthTransformPoint(parentInverse,MouthContact::RotateAround(pivot,worldDelta,worldPosition));
  if(!PoseMath::Finite(part.writtenPosition))continue;
  void* args[]{&part.writtenPosition};
  Call(SetLocalPosition,part.bone,args,&part.moved);
  const auto localDelta=PoseMath::Multiply(PoseMath::Multiply(PoseMath::Inverse(parentRotation),worldDelta),parentRotation);
  part.writtenRotation=PoseMath::Multiply(localDelta,part.baseRotation);
  part.rotated=WriteRotation(part.bone,part.writtenRotation);
 }
}

void PumpMouth(float dt){
 mouthContact.insertedDuringPlayback=false;
 mouthContact.liquidPelvisInserted=false;
 mouthContact.liquidMouthInserted=false;
 using namespace MouthContact;
 using enum Attachment;
 if(mouthContact.rebind){ClearMouthBinding();mouthContact.attemptedTarget=0;mouthContact.rebind=false;}
 if(mouthContact.target==Off||mouthContact.meshIni.empty()){
  ClearMouthBinding();
  if(mouthContact.target==Off)mouthContact.status="吸附未啟用";
  return;
 }
 const std::string activeMainId = Living(pose.model) ? Presets::Identity(ObjectName(pose.model)) : lastControlled;
 if(!pose.pins||pose.mode!=Mode::Custom||!Presets::MaleAdministrator(activeMainId)||
    !leases->owns(pose.root,id,pose.lease)||!leases->owns(pose.reverse.root,id,pose.reverse.lease)){
  ClearMouthBinding();mouthContact.attemptedTarget=0;
  mouthContact.status="等待男管理員播放配對動畫";
  return;
 }
 if(mouthContact.sourceLease!=pose.lease||mouthContact.targetLease!=pose.reverse.lease)ClearMouthBinding();
 if(!mouthContact.pins){
  if(mouthContact.attemptedTarget==pose.reverse.lease)return;
  mouthContact.attemptedTarget=pose.reverse.lease;
  if(!BindMouth())return;
 }
 ReferenceMatrix pelvisWorld{};
 if(!Living(mouthContact.pelvis)||
    !Value(LocalToWorld,mouthContact.pelvis,pelvisWorld)){
  ClearMouthBinding();mouthContact.status="男管理員骨盆姿勢已失效";return;
 }
 const EfmiBridge::Mesh* mesh=nullptr;
 const EfmiBridge::Mesh* rootMesh=nullptr;
 for(auto& mod:efmiScan.mods)if(mod.file==mouthContact.meshIni)
  for(auto& candidate:mod.meshes){
   if(candidate.name==mouthContact.meshName)mesh=&candidate;
   if(!mouthContact.rootMeshName.empty()&&candidate.name==mouthContact.rootMeshName)rootMesh=&candidate;
  }
 if(!mesh||(!mouthContact.rootMeshName.empty()&&!rootMesh)){
  UpdateMouthAudio(false);mouthContact.rootTouching=false;return;
 }
 if(!rootMesh)rootMesh=mesh;
 const bool audioPlaying=!pose.scrubbing&&((!pose.partnerStopped&&!pose.clipPaused)||
  (pose.controlledClip&&!pose.mainStopped&&!pose.mainPaused));
 auto bufferWorld=[&](Vector3 a){
  return MouthTransformPoint(pelvisWorld,MouthTransformPoint(mouthContact.inverseBind,a));
 };
 auto point=[](Vector3 a,const EfmiBridge::Mesh& part){
  auto v=ExternalMesh::Transform({a.x,a.y,a.z},part.values);
  return Vector3{v[0],v[1],v[2]};
 };
 auto geometry=mouthContact.geometry;
 auto pivot=point(geometry.base,*rootMesh),tip=point(geometry.tip,*mesh);
 Probe probe{bufferWorld(pivot),bufferWorld(tip)};
 RefreshMouthBaseline();
 const bool rendererReady=ConnectMouthRenderer()&&(!groupMainModel||mouthContact.submitInstance!=nullptr);
 auto origin=bufferWorld({});
 auto x=Subtract(bufferWorld({1,0,0}),origin);
 auto y=Subtract(bufferWorld({0,1,0}),origin);
 auto z=Subtract(bufferWorld({0,0,1}),origin);
 const auto aim=[&](Vector3 worldDirection,float maxAngleRad=1.04719755f){
  Vector3 localDirection{};
  if(!ToLocalDelta(x,y,z,worldDirection,localDirection))return PoseMath::Quaternion{};
  return AimRotation(Subtract(tip,pivot),localDirection,maxAngleRad);
 };
 const float step=std::isfinite(dt)&&dt>0?1-std::exp(-24.f*std::min(dt,.05f)):0;
 const auto publish=[&]{
  const auto& r=mouthContact.followRotation;
  const bool rotated=r.x*r.x+r.y*r.y+r.z*r.z>1e-7f;
  const bool published=rotated&&PublishMouthFollow(pivot,r);
  if(!published&&(!mouthContact.following||mouthContact.submitted)){
   const bool keepEngaged=mouthContact.following&&!rotated;
   ReleaseMouthFollow();
   mouthContact.following=keepEngaged;
  }
  return published;
 };
 const auto& offset=mouthContact.attachmentOffsets[static_cast<size_t>(mouthContact.target)-1];
 if(mouthContact.target!=Chest&&mouthContact.target!=Mouth&&mouthContact.target!=Armpit&&paizuriTouch.targetRoot==pose.reverse.root){
  paizuriTouch.active=false;
 }
 auto readChestAnchor=[&](Vector3& outAnchor)->bool{
  Vector3 leftPos{},rightPos{},parentPos{},headPos{},baseAnchor{};
  PoseMath::Quaternion bodyRot{};
  AttachmentAxes chestAxes{};
  const bool ok=Living(mouthContact.chestLeft)&&Living(mouthContact.chestRight)&&
        Living(mouthContact.chestParent)&&Living(mouthContact.chestHead)&&
        Value(Position,mouthContact.chestLeft,leftPos)&&Value(Position,mouthContact.chestRight,rightPos)&&
        Value(Position,mouthContact.chestParent,parentPos)&&Value(Position,mouthContact.chestHead,headPos)&&
        Value(WorldRotation,pose.reverse.root,bodyRot)&&PoseMath::Normalize(bodyRot)&&
        ChestAnchor(leftPos,rightPos,parentPos,headPos,PoseMath::Rotate(bodyRot,{0,0,1}),baseAnchor,&chestAxes);
  if(!ok)return false;
  outAnchor=OffsetAnchor(baseAnchor,chestAxes,mouthContact.attachmentOffsets[static_cast<size_t>(Chest)-1]);
  return Finite(outAnchor);
 };
 auto updateChannelPhysics=[&](const Probe& shaftProbe,const Vector3& chanAnchor,bool chanValid,bool followGate,bool primaryMode,int breastSideMask,bool driveBreast)->ChestContactSample{
  ChestContactSample sample{};
  if(chanValid){
   sample=MeasureChestContact(shaftProbe,chanAnchor,followGate);
   // Track a fixed material point on the penis shaft (not closestPoint!) so passive axial thrusting
   // by the controlled actor produces full relative velocity even when the partner stays stationary.
   const Vector3 shaftRef=PoseMath::Lerp(shaftProbe.base,shaftProbe.tip,0.55f);
   Vector3 relVel{};
   if(mouthContact.paizuriHasPrev&&std::isfinite(dt)&&dt>1e-4f&&dt<=0.15f){
    const auto dShaft=Subtract(shaftRef,mouthContact.paizuriPrevShaft);
    const auto dAnchor=Subtract(chanAnchor,mouthContact.paizuriPrevAnchor);
    if(MouthContact::Length(dShaft)<0.35f&&MouthContact::Length(dAnchor)<0.35f){
     relVel=Scale(Subtract(dShaft,dAnchor),1.f/dt);
    }
   }
   mouthContact.paizuriPrevShaft=shaftRef;
   mouthContact.paizuriPrevAnchor=chanAnchor;
   mouthContact.paizuriHasPrev=true;

   // Detect pubic/pelvis base bottom-out deceleration against the channel for fleshy bounce impulse.
   const float baseDist=MouthContact::Length(Subtract(shaftProbe.base,chanAnchor));
   if(mouthContact.paizuriHasBasePrev&&std::isfinite(dt)&&dt>1e-4f&&dt<=0.15f){
    const float approachSpeed=std::clamp((mouthContact.paizuriPrevBaseDist-baseDist)/dt,-3.f,3.f);
    if(audioPlaying&&sample.engagement>0.20f&&baseDist<0.165f&&
       mouthContact.paizuriPrevApproachSpeed>0.16f&&approachSpeed<mouthContact.paizuriPrevApproachSpeed*0.55f){
     const float pulse=std::clamp((mouthContact.paizuriPrevApproachSpeed-std::max(0.f,approachSpeed))/0.70f,0.f,1.f);
     mouthContact.paizuriImpactPulse=std::max(mouthContact.paizuriImpactPulse,pulse);
    }
    mouthContact.paizuriPrevApproachSpeed=approachSpeed;
    mouthContact.paizuriImpactPulse*=std::exp(-dt/0.085f);
    if(mouthContact.paizuriImpactPulse<0.005f)mouthContact.paizuriImpactPulse=0.f;
   }else{
    mouthContact.paizuriPrevApproachSpeed=0.f;
    mouthContact.paizuriImpactPulse=0.f;
   }
   mouthContact.paizuriPrevBaseDist=baseDist;
   mouthContact.paizuriHasBasePrev=true;

   const float rubSpeed=audioPlaying?MouthContact::Length(relVel):0.f;
   const float blend=std::isfinite(dt)&&dt>0.f?1.f-std::exp(-std::min(dt,0.05f)*10.f):1.f;
   mouthContact.paizuriRubActivity+=(rubSpeed-mouthContact.paizuriRubActivity)*blend;
   if(driveBreast){
    paizuriTouch.active=sample.engagement>0.02f;
    paizuriTouch.targetRoot=pose.reverse.root;
    paizuriTouch.sideMask=breastSideMask;
    paizuriTouch.engagement=sample.engagement;
    paizuriTouch.relativeVel=audioPlaying?relVel:Vector3{};
    paizuriTouch.impactImpulse=audioPlaying?mouthContact.paizuriImpactPulse:0.f;
   }
  }else{
   mouthContact.paizuriHasPrev=false;
   mouthContact.paizuriHasBasePrev=false;
   mouthContact.paizuriRubActivity=0.f;
   mouthContact.paizuriImpactPulse=0.f;
   if(driveBreast&&paizuriTouch.targetRoot==pose.reverse.root)paizuriTouch.active=false;
  }
  if(primaryMode){
   mouthContact.insertedDuringPlayback=audioPlaying&&chanValid&&rendererReady&&sample.active;
   UpdatePaizuriAudio(audioPlaying&&chanValid&&rendererReady&&sample.active&&mouthContact.paizuriRubActivity>0.035f);
  }
  return sample;
 };
 if(mouthContact.target!=Mouth){
  Vector3 anchor{},audioAnchor{};
  bool valid=false;
  const bool pelvic=mouthContact.target==Pelvis;
  const bool chest=mouthContact.target==Chest;
  const bool foot=mouthContact.target==Foot;
  const bool armpit=mouthContact.target==Armpit;
  const bool channelMode=chest||foot||armpit;
  const bool axisMode=pelvic||channelMode;
  AttachmentAxes footAxesL{},footAxesR{};
  bool hasFootL=false,hasFootR=false;
  FootGeometry footGeom{};
  FootAimResult footAim{};
  Vector3 footPosLWorld{},footPosRWorld{};
  if(!channelMode)UpdateMouthAudio(false);
  const Vector3 probeMid=PoseMath::Lerp(probe.base,probe.tip,0.55f);
  if(pelvic){
   ReferenceMatrix transform{};
   valid=Living(mouthContact.targetPelvis)&&Value(LocalToWorld,mouthContact.targetPelvis,transform);
   if(valid){
    audioAnchor=MouthTransformPoint(transform,mouthContact.pelvicAnchorLocal);
    anchor=MouthTransformPoint(transform,OffsetAnchor(mouthContact.pelvicAnchorLocal,mouthContact.pelvicAxesLocal,offset));
   }
  }else if(chest){
   valid=readChestAnchor(anchor);
  }else if(foot){
   Vector3 fl{},tl{},cl{},fr{},tr{},cr{};
   PoseMath::Quaternion rl{},rr{};
   hasFootL=Living(mouthContact.footL)&&Living(mouthContact.toeL)&&Value(Position,mouthContact.footL,fl)&&Value(Position,mouthContact.toeL,tl);
   const bool hasCL=hasFootL&&Living(mouthContact.calfL)&&Value(Position,mouthContact.calfL,cl);
   const bool hasRL=hasFootL&&Value(WorldRotation,mouthContact.footL,rl)&&PoseMath::Normalize(rl);
   hasFootR=Living(mouthContact.footR)&&Living(mouthContact.toeR)&&Value(Position,mouthContact.footR,fr)&&Value(Position,mouthContact.toeR,tr);
   const bool hasCR=hasFootR&&Living(mouthContact.calfR)&&Value(Position,mouthContact.calfR,cr);
   const bool hasRR=hasFootR&&Value(WorldRotation,mouthContact.footR,rr)&&PoseMath::Normalize(rr);
   footPosLWorld=fl;footPosRWorld=fr;
   const float footClearM=mouthContact.footClearanceCm*0.01f;
   if(BuildFootGeometry(hasFootL,fl,tl,hasCL,cl,hasFootR,fr,tr,hasCR,cr,true,probeMid,
                        mouthContact.following?mouthContact.footActiveSide:0,
                        mouthContact.footMode,offset,footClearM,footGeom,mouthContact.footRotDeg,
                        hasRL,rl,hasRR,rr,mouthContact.footDoubleOffsetCm)){
    mouthContact.footIsDouble=footGeom.isDouble;
    mouthContact.footActiveSide=footGeom.activeSide;
    footAxesL=footGeom.axesL;footAxesR=footGeom.axesR;
    footAim=SolveFootContact(probe,footGeom,mouthContact.following,footClearM);
    mouthContact.lastFootGeom=footGeom;
    mouthContact.lastFootAlert=footAim.penetrating||footAim.ankleSpreadRad>0.005f;
    anchor=footAim.engaged?footAim.contactPoint:footGeom.anchor;
    valid=Finite(anchor);
   }
  }else if(armpit){
   Vector3 ul{},ur{},sp{},hd{},baseAnchor{};
   PoseMath::Quaternion bodyRot{};
   AttachmentAxes armpitAxes{};
   if(Living(mouthContact.armpitUpperL)&&Living(mouthContact.armpitUpperR)&&
      Living(mouthContact.armpitSpine)&&Living(mouthContact.armpitHead)&&
      Value(Position,mouthContact.armpitUpperL,ul)&&Value(Position,mouthContact.armpitUpperR,ur)&&
      Value(Position,mouthContact.armpitSpine,sp)&&Value(Position,mouthContact.armpitHead,hd)&&
      Value(WorldRotation,pose.reverse.root,bodyRot)&&PoseMath::Normalize(bodyRot)&&
      ArmpitAnchor(ul,ur,sp,hd,PoseMath::Rotate(bodyRot,{0,0,1}),true,probeMid,
                   mouthContact.following?mouthContact.armpitActiveSide:0,
                   baseAnchor,&armpitAxes,&mouthContact.armpitActiveSide)){
    anchor=OffsetAnchor(baseAnchor,armpitAxes,offset);
    valid=Finite(anchor);
   }
  }else valid=ReadPalmAnchor(mouthContact.handAnchorBones,mouthContact.target==LeftHand,offset,anchor);
  valid=valid&&Finite(anchor);
  if(valid)MarkAttachmentWorld(mouthContact.target,anchor);
  const auto direction=Subtract(anchor,probe.base);
  Vector3 relative{};
  const bool pelvisAimMode=pelvic||chest||armpit;
  if(valid&&pelvisAimMode)valid=ToLocalDelta(x,y,z,direction,relative);
  const auto approach=valid&&pelvisAimMode?FollowPelvis({pivot,tip},Add(pivot,relative)):PelvicApproach{};
  const auto gate=foot?(valid&&footAim.engaged?FollowGate::Accepted:FollowGate::Distance)
                      :(valid&&!pelvisAimMode?FollowPoint(probe,anchor,mouthContact.following):approach.gate);
  mouthContact.following=rendererReady&&gate==FollowGate::Accepted;
  if(pelvic&&mouthContact.following)mouthContact.followRotation=approach.rotation;
  else if(foot){
   // Single-foot mode bends shaft tangent onto the sole clearance plane (zero foot penetration);
   // double-foot mode aims shaft directly through the midpoint between both arches.
   const float maxAimRad=footGeom.isDouble?1.36f:1.04719755f;
   const auto targetRot=mouthContact.following?aim(footAim.worldAimDirection,maxAimRad):PoseMath::Quaternion{};
   mouthContact.followRotation=PoseMath::Nlerp(mouthContact.followRotation,targetRot,step);
  }else if(chest||armpit){
   const auto targetRot=mouthContact.following?approach.rotation:PoseMath::Quaternion{};
   mouthContact.followRotation=PoseMath::Nlerp(mouthContact.followRotation,targetRot,step);
  }else{
   const auto rotation=mouthContact.following?aim(direction):PoseMath::Quaternion{};
   mouthContact.followRotation=PoseMath::Nlerp(mouthContact.followRotation,rotation,step);
  }
  const bool published=publish();
  const auto aimedTip=bufferWorld(RotateAround(pivot,mouthContact.followRotation,tip));
  const bool pelvicInsertedNow=pelvic&&valid&&rendererReady&&
   (CrossesPelvicAnchor({probe.base,published?aimedTip:probe.tip},anchor)||
    MouthContact::Length(Subtract(anchor,aimedTip))<0.085f);
  if(pelvicInsertedNow){
   const Vector3 tipWorld=published?aimedTip:probe.tip;
   const Vector3 axisVec=Subtract(tipWorld,probe.base);
   const float axisLen=MouthContact::Length(axisVec);
   const Vector3 axisDir=axisLen>1e-4f?Scale(axisVec,1.f/axisLen):Vector3{0.f,0.3f,-1.f};
   const float proj=std::clamp(Dot(Subtract(anchor,probe.base),axisDir),0.f,axisLen);
   const Vector3 shaftCenterAtOrifice=Add(probe.base,Scale(axisDir,proj));
   const Vector3 outDir=Scale(axisDir,-1.f);
   mouthContact.liquidPelvisInserted=true;
   mouthContact.liquidPelvisOutDir=outDir;
   mouthContact.liquidPelvisPos=Add(shaftCenterAtOrifice,Scale(outDir,0.008f));
  }
  ChestContactSample channelSample{};
  if(chest){
   channelSample=updateChannelPhysics({probe.base,published?aimedTip:probe.tip},anchor,valid,mouthContact.following,true,3,true);
  }else if(armpit){
   const int sideMask=(mouthContact.armpitActiveSide>=0)?1:2;
   channelSample=updateChannelPhysics({probe.base,published?aimedTip:probe.tip},anchor,valid,mouthContact.following,true,sideMask,true);
  }else if(foot){
   channelSample=updateChannelPhysics({probe.base,published?aimedTip:probe.tip},anchor,valid,mouthContact.following,true,0,false);
   // Organic rhythmic + climax-linked toe curl when foot contact is active (restored cleanly in RemoveMouthLayer).
   const float effDt=std::isfinite(dt)&&dt>0.f?std::min(dt,0.05f):0.f;
   if(audioPlaying&&channelSample.active)mouthContact.toeCurlPhase+=effDt*(3.2f+std::min(mouthContact.paizuriRubActivity,2.f)*4.0f);
   const float climaxBoost=interactionAudio.burst?1.0f:std::clamp(mouthContact.paizuriImpactPulse*0.65f,0.f,0.65f);
   const float baseCurl=(valid&&channelSample.active)
    ?std::clamp(channelSample.engagement*(0.10f+std::min(mouthContact.paizuriRubActivity,1.5f)*0.08f+climaxBoost*0.14f),0.f,0.31f)
    :0.f;
   const bool curlLeft=baseCurl>0.002f&&hasFootL&&(mouthContact.footIsDouble||mouthContact.footActiveSide==-1);
   const bool curlRight=baseCurl>0.002f&&hasFootR&&(mouthContact.footIsDouble||mouthContact.footActiveSide==1);
   const float waveL=1.f+0.22f*std::sin(mouthContact.toeCurlPhase);
   const float waveR=1.f+0.22f*std::sin(mouthContact.toeCurlPhase+0.65f);
   const float targetL=curlLeft?std::clamp(baseCurl*waveL,0.f,0.32f):0.f;
   const float targetR=curlRight?std::clamp(baseCurl*waveR,0.f,0.32f):0.f;
   const float curlAlpha=effDt>0.f?1.f-std::exp(-10.f*effDt):1.f;
   mouthContact.toeCurlL+=(targetL-mouthContact.toeCurlL)*curlAlpha;
   mouthContact.toeCurlR+=(targetR-mouthContact.toeCurlR)*curlAlpha;
   auto applyToeCurl=[](void* toeBone,const AttachmentAxes& fAxes,float angle,MouthRuntime::ToeBoneWrite& tw){
    tw.bone=toeBone;tw.rotated=false;
    if(!Living(toeBone)||angle<=0.002f)return;
    Vector3 worldAxis=Cross(fAxes.up,fAxes.forward);
    if(!Normalize(worldAxis))return;
    PoseMath::Quaternion toeWorld{},toeLocal{};
    if(!Value(WorldRotation,toeBone,toeWorld)||!PoseMath::Normalize(toeWorld)||!Rotation(toeBone,toeLocal))return;
    Vector3 localAxis=PoseMath::Rotate(PoseMath::Inverse(toeWorld),worldAxis);
    if(!Normalize(localAxis))return;
    const float half=angle*0.5f;
    const PoseMath::Quaternion delta{localAxis.x*std::sin(half),localAxis.y*std::sin(half),localAxis.z*std::sin(half),std::cos(half)};
    tw.baseRotation=toeLocal;
    tw.writtenRotation=PoseMath::Multiply(toeLocal,delta);
    tw.rotated=WriteRotation(toeBone,tw.writtenRotation);
   };
   if(hasFootL)applyToeCurl(mouthContact.toeL,footAxesL,mouthContact.toeCurlL,mouthContact.toeWriteL);
   if(hasFootR)applyToeCurl(mouthContact.toeR,footAxesR,mouthContact.toeCurlR,mouthContact.toeWriteR);
   // Gentle outward ankle cradle spread in double-foot mode when soles are narrower than clearance.
   const float targetSpread=(valid&&footGeom.isDouble&&footAim.engaged&&channelSample.active)?footAim.ankleSpreadRad:0.f;
   mouthContact.footSpreadAngle+=(targetSpread-mouthContact.footSpreadAngle)*curlAlpha;
   auto applyFootSpread=[&](void* footBone,const Vector3& fPos,const AttachmentAxes& fAxes,float angle,MouthRuntime::ToeBoneWrite& fw){
    fw.bone=footBone;fw.rotated=false;
    if(!Living(footBone)||angle<=0.004f)return;
    Vector3 toCenter=Subtract(footGeom.anchor,fPos);
    if(!Normalize(toCenter))return;
    const float rollSign=Dot(Cross(fAxes.forward,toCenter),fAxes.up)>=0.f?-1.f:1.f;
    Vector3 worldAxis=fAxes.up;
    if(!Normalize(worldAxis))return;
    PoseMath::Quaternion footWorld{},footLocal{};
    if(!Value(WorldRotation,footBone,footWorld)||!PoseMath::Normalize(footWorld)||!Rotation(footBone,footLocal))return;
    Vector3 localAxis=PoseMath::Rotate(PoseMath::Inverse(footWorld),worldAxis);
    if(!Normalize(localAxis))return;
    const float half=angle*rollSign*0.5f;
    const PoseMath::Quaternion delta{localAxis.x*std::sin(half),localAxis.y*std::sin(half),localAxis.z*std::sin(half),std::cos(half)};
    fw.baseRotation=footLocal;
    fw.writtenRotation=PoseMath::Multiply(footLocal,delta);
    fw.rotated=WriteRotation(footBone,fw.writtenRotation);
   };
   if(hasFootL)applyFootSpread(mouthContact.footL,footPosLWorld,footAxesL,mouthContact.footSpreadAngle,mouthContact.footWriteL);
   if(hasFootR)applyFootSpread(mouthContact.footR,footPosRWorld,footAxesR,mouthContact.footSpreadAngle,mouthContact.footWriteR);
  }
  if(pelvic&&valid&&rendererReady&&audioPlaying)
   mouthContact.insertedDuringPlayback=audioPlaying&&CrossesPelvicAnchor({probe.base,published?aimedTip:probe.tip},anchor);
  const float tipGap=valid?MouthContact::Length(Subtract(anchor,aimedTip)):0.f;
  float rootGap=0;
  if(pelvic&&valid&&rendererReady&&ToLocalDelta(x,y,z,Subtract(audioAnchor,probe.base),relative)){
   const auto audioAim=FollowPelvis({pivot,tip},Add(pivot,relative));
   if(audioAim.gate==FollowGate::Accepted){
    const auto audioTip=bufferWorld(RotateAround(pivot,audioAim.rotation,tip));
    rootGap=RootSurfaceDistance({probe.base,audioTip},audioAnchor);
    const bool entered=EnterRootContact(rootGap,mouthContact.rootTouching);
    if(entered&&audioPlaying&&PlayPelvicAudio())++mouthContact.rootAudioPlays;
   }else mouthContact.rootTouching=false;
  }else mouthContact.rootTouching=false;
  const auto now=GetTickCount64();
  if(!rendererReady)mouthContact.status="DIH 追蹤需要本版內建 EFMI";
  else if(!valid)mouthContact.status="吸附目標骨架姿勢已失效";
  else if(published&&mouthContact.renderCount&&now-mouthContact.submittedAt>500&&
          mouthContact.renderCount()==mouthContact.renderCountAtSubmit)
   mouthContact.status="已送出追蹤資料，等待 EFMI 繪製 DIH";
  else if(pelvisAimMode&&mouthContact.following&&attachmentUsesRyu&&approach.reach>approach.length+.01f)
   mouthContact.status="定位點超出模型長度，請微調站位或吸附點";
  else if(chest&&channelSample.active)mouthContact.status="DIH 軸線已對準乳溝（乳交互動中）";
  else if(foot&&channelSample.active)mouthContact.status=mouthContact.footIsDouble?"DIH 軸線已對準足部（雙足互動中）":"DIH 軸線已對準足部（單足互動中）";
  else if(armpit&&channelSample.active)mouthContact.status="DIH 軸線已對準腋窩（腋交互動中）";
  else if(mouthContact.following)mouthContact.status=pelvic?"DIH 軸線已對準骨盆定位點":chest?"DIH 軸線已對準乳溝定位點":foot?"DIH 軸線已對準足部定位點":armpit?"DIH 軸線已對準腋窩定位點":"DIH 末端追蹤接觸點";
  else mouthContact.status="等待 DIH 靠近吸附點";
  if(now-mouthContact.lastTrace>1500){
   mouthContact.lastTrace=now;
   std::string dbg;
   if(mouthContact.getDebug){
    int cbFound=0,hasPos=0;float ix=0,iy=0,iz=0;ULONGLONG hits=0,misses=0;UINT entries=0;
    mouthContact.getDebug(&cbFound,&hasPos,&ix,&iy,&iz,&hits,&misses,&entries);
    dbg=" cb="+std::to_string(cbFound)+" pos="+std::to_string(hasPos)+
        " max_inst="+std::to_string(static_cast<int>(ix))+
        " hits="+std::to_string(hits)+" misses="+std::to_string(misses)+" entries="+std::to_string(entries);
   }
   Log("Attachment follow: target="+std::string(AttachmentKey(mouthContact.target))+
       " gate="+FollowGateName(gate)+" distance_cm="+std::to_string(MouthContact::Length(Subtract(anchor,probe.tip))*100)+
       (pelvic?" reach_cm="+std::to_string(approach.reach*100)+" length_cm="+std::to_string(approach.length*100)+
        " tip_gap_cm="+std::to_string(tipGap*100)+" root_gap_cm="+std::to_string(rootGap*100)+" root_touch="+std::to_string(mouthContact.rootTouching)+
        " audio_plays="+std::to_string(mouthContact.rootAudioPlays):"")+
       " submitted="+std::to_string(published)+" gpu_updates="+
       std::to_string(mouthContact.renderCount?mouthContact.renderCount():0)+dbg);
  }
  return;
 }
 Vector3 head{};
 PoseMath::Quaternion headRotation{};
 if(!Value(Position,pose.targetHead,head)||!Value(WorldRotation,pose.targetHead,headRotation)||
    !PoseMath::Normalize(headRotation)){
  ClearMouthBinding();mouthContact.status="嘴部姿勢已失效";return;
 }
 Entrance entrance{
  Add(head,PoseMath::Rotate(headRotation,mouthContact.mouthOffset)),
  PoseMath::Rotate(headRotation,mouthContact.mouthRight),
  PoseMath::Rotate(headRotation,mouthContact.mouthUp),
  PoseMath::Rotate(headRotation,mouthContact.mouthOut)};
 const bool lipReference=UpdateMouthEntrance(entrance,head);
 entrance.center=OffsetAnchor(entrance.center,{entrance.right,entrance.up,entrance.outward},offset);
 MarkAttachmentWorld(Mouth,entrance.center);
 Vector3 desired{};
 const float separation=MouthContact::Length(Subtract(entrance.center,probe.tip));
 const auto gate=FollowTarget(entrance,probe,mouthContact.following,desired,attachmentUsesRyu);
 mouthContact.following=rendererReady&&gate==FollowGate::Accepted;
 const auto targetRotation=mouthContact.following?aim(Add(Subtract(probe.tip,probe.base),desired)):PoseMath::Quaternion{};
 mouthContact.followRotation=PoseMath::Nlerp(mouthContact.followRotation,targetRotation,step);
 auto smoothedTip=bufferWorld(RotateAround(pivot,mouthContact.followRotation,tip));
 if(!attachmentUsesRyu&&std::abs(Dot(Subtract(smoothedTip,probe.tip),entrance.outward))>.0004f){
  auto constrained=ProjectToTipDepth(entrance,probe,smoothedTip);
  mouthContact.followRotation=aim(Subtract(constrained,probe.base));
  auto corrected=bufferWorld(RotateAround(pivot,mouthContact.followRotation,tip));
  if(std::abs(Dot(Subtract(corrected,probe.tip),entrance.outward))>.0004f)mouthContact.followRotation={};
 }
 const auto& rotation=mouthContact.followRotation;
 const bool published=publish();
 if(published)probe.tip=bufferWorld(RotateAround(pivot,rotation,tip));
 // Coexisting Paizuri + Blowjob (乳口交): when the shaft passes through cleavage en route to the mouth,
 // simultaneously drive breast squeeze & axial thrust jiggle without interrupting mouth lip/audio behavior.
 {
  Vector3 coexistChestAnchor{};
  const bool coexistChestValid=readChestAnchor(coexistChestAnchor);
  updateChannelPhysics(probe,coexistChestAnchor,coexistChestValid,false,false,3,true);
 }
 float target=0,thickness=0;
 bool touching=false,retainedOverlap=false,inserted=false;
 if(lipReference){
  const auto& bytes=published?mouthContact.followBytes:mouthContact.sourceBytes;
  auto zero=Subtract(origin,entrance.center);
  for(size_t i=0;i<mouthContact.vertices.size();++i){
   auto v=mouthContact.vertices[i];
   auto point=Add(zero,Add(Scale(x,ExternalMesh::Get<float>(bytes,v)),
                          Add(Scale(y,ExternalMesh::Get<float>(bytes,v+4)),
                              Scale(z,ExternalMesh::Get<float>(bytes,v+8)))));
   mouthContact.lipFrameVertices[i]={Dot(point,entrance.right),Dot(point,entrance.up),Dot(point,entrance.outward)};
  }
  const auto lipFrame=[&](Vector3 world){
   const auto p=Subtract(world,entrance.center);
   return Vector3{Dot(p,entrance.right),Dot(p,entrance.up),Dot(p,entrance.outward)};
  };
  const Probe contactProbe{lipFrame(probe.base),lipFrame(probe.tip)};
  const Vector3 half{entrance.width*.72f,entrance.height,.0015f};
  touching=LipBoxContact(mouthContact.lipFrameVertices,mouthContact.triangles,half,mouthContact.contactRayHits);
  if(touching){
   const bool alreadyEntered=mouthContact.lips.HasEntered();
   const bool inside=LipInsertionContact(mouthContact.lipFrameVertices,mouthContact.triangles,contactProbe,half,mouthContact.contactRayHits);
   inserted=!alreadyEntered&&inside;
   mouthContact.insertedDuringPlayback=audioPlaying&&rendererReady&&inside;
   if(inserted||alreadyEntered){
    thickness=ShaftThickness(mouthContact.lipFrameVertices,mouthContact.triangles,contactProbe,mouthContact.sectionHits);
    target=OpeningForThickness(thickness);
   }
  }else if(mouthContact.lips.touching){
   retainedOverlap=RetainLipContact(mouthContact.lipFrameVertices,mouthContact.triangles,entrance,half,
                                    mouthContact.lips.HasEntered(),mouthContact.contactRayHits,
                                    mouthContact.lips.opening);
  }
 }
 mouthContact.lips.Step(touching,retainedOverlap,inserted,target,dt);
 if(rendererReady&&lipReference&&(mouthContact.lips.HasEntered()||retainedOverlap||mouthContact.insertedDuringPlayback)){
  const float halfW=std::clamp(entrance.width*0.46f,0.014f,0.032f);
  mouthContact.liquidMouthInserted=true;
  mouthContact.liquidMouthOutDir=entrance.outward;
  mouthContact.liquidMouthLeftPos=Add(Subtract(entrance.center,Scale(entrance.right,halfW)),
   Subtract(Scale(entrance.outward,0.022f),Scale(entrance.up,0.008f)));
  mouthContact.liquidMouthRightPos=Add(Add(entrance.center,Scale(entrance.right,halfW)),
   Subtract(Scale(entrance.outward,0.022f),Scale(entrance.up,0.008f)));
 }
 UpdateMouthAudio(audioPlaying&&rendererReady&&mouthContact.lips.touching);
 auto now=GetTickCount64();
 if(!rendererReady)mouthContact.status="DIH 追蹤需要本版內建 EFMI";
 else if(published&&mouthContact.renderCount&&now-mouthContact.submittedAt>500&&
         mouthContact.renderCount()==mouthContact.renderCountAtSubmit)
  mouthContact.status="已送出追蹤資料，等待 EFMI 繪製 DIH";
 else if(mouthContact.following)mouthContact.status="DIH 末端追蹤嘴部";
 else mouthContact.status=mouthContact.lips.touching?"嘴部接觸中":"等待 DIH 靠近嘴部正面";
 if(now-mouthContact.lastTrace>1500){
  mouthContact.lastTrace=now;
  Log("Mouth follow: distance_cm="+std::to_string(separation*100)+
      " tip_gap_cm="+std::to_string(MouthContact::Length(Subtract(entrance.center,probe.tip))*100)+
      " gate="+FollowGateName(gate)+" base_front_cm="+std::to_string(Dot(Subtract(probe.base,entrance.center),entrance.outward)*100)+
      " tip_front_cm="+std::to_string(Dot(Subtract(probe.tip,entrance.center),entrance.outward)*100)+
      " lip_reference="+std::to_string(lipReference)+" open_gap_cm="+std::to_string(entrance.gap*100)+
      " lip_collision="+std::to_string(touching)+" lip_inserted="+std::to_string(inserted)+
      " lip_held="+std::to_string(mouthContact.lips.HasEntered())+" lip_retained="+std::to_string(retainedOverlap)+
      " section_mm="+std::to_string(thickness*1000)+
      " requested_gap_mm="+std::to_string(mouthContact.lips.requested*1000)+" submitted="+std::to_string(published)+
      " face_writes="+std::to_string(mouthContact.faceWrites)+
      " gpu_updates="+std::to_string(mouthContact.renderCount?mouthContact.renderCount():0));
 }
 if(mouthContact.lips.opening<.002f)return;
 bool applied=false;
 for(auto& shape:mouthContact.faceShapes){
  if(!Living(shape.renderer)||Call(SharedMesh,shape.renderer)!=shape.mesh)continue;
  void* get[]{&shape.index};
  if(!Value(GetBlendWeight,shape.renderer,shape.base,get)||!std::isfinite(shape.base))continue;
  shape.written=std::max(shape.base,std::clamp(mouthContact.lips.opening/.065f,0.f,1.f)*100);
  if(shape.written==shape.base){applied=true;continue;}
  void* set[]{&shape.index,&shape.written};bool succeeded=false;
  Call(SetBlendWeight,shape.renderer,set,&succeeded);
  shape.changed=succeeded;applied|=succeeded;
  if(succeeded)++mouthContact.faceWrites;
 }
 if(applied)return;
 PoseMath::Quaternion jawRotation{},animationBase{};
 if(!Living(mouthContact.jaw)||!Value(WorldRotation,mouthContact.jaw,jawRotation)||
    !PoseMath::Normalize(jawRotation)||!Rotation(mouthContact.jaw,animationBase)){
  mouthContact.status=published?"DIH 正在追蹤，角色缺少可用張嘴形變":"角色張嘴形變或下顎骨已失效";
  return;
 }
 auto axis=PoseMath::Rotate(PoseMath::Inverse(jawRotation),entrance.right);
 Vector3 jawPivot{};
 if(!Value(Position,mouthContact.jaw,jawPivot))return;
 const auto lever=std::abs(Dot(Subtract(entrance.center,jawPivot),entrance.outward));
 const float angle=JawAngle(mouthContact.lips.opening,entrance.gap,lever)*.5f;
 if(angle<.001f)return;
 auto delta=PoseMath::Quaternion{axis.x*std::sin(angle),axis.y*std::sin(angle),axis.z*std::sin(angle),std::cos(angle)};
 mouthContact.base=animationBase;
 mouthContact.written=PoseMath::Multiply(animationBase,delta);
 mouthContact.wrote=WriteRotation(mouthContact.jaw,mouthContact.written);
 if(mouthContact.wrote){
  ++mouthContact.faceWrites;
  const auto worldDelta=PoseMath::Quaternion{
   entrance.right.x*std::sin(angle),entrance.right.y*std::sin(angle),
   entrance.right.z*std::sin(angle),std::cos(angle)};
  ApplyLowerFaceHinge(jawPivot,worldDelta);
 }
}
