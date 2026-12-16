#include "overlay_panel.cpp"
#include <iostream>

int main() {
 using namespace InteractionPanel;
 expanded=true;
 width=620;
 height=720;
 auto tabs=PageTabs(82);
 if(tabs.size()!=8 || FixedRowsEnd!=150)return 1;
 for(const auto& tab:tabs){
  page=tab.id;
  Build();
  if(rows.size()<=2 || rows[0].action!=Action::ActorBar || rows[1].action!=Action::Page)return 2;
 }
 Row offset;
 offset.action=Action::AttachmentTuning;offset.slider=true;offset.low=-5;offset.high=5;offset.step=.1f;offset.index=2;
 rows={offset};
 static Command last{};
 execute=[](Command command){last=command;};
 if(StepButtonAt(offset,SliderStart(false,0)+5)!=-1 || StepButtonAt(offset,SliderEnd(false)-5)!=1)return 8;
 StepTune(0,1);StepTune(0,1);
 if(last.action!=Action::AttachmentTuning||last.index!=2||std::abs(last.value-.2f)>.0001f)return 9;
 rows[0].value=-5;StepTune(0,-1);if(last.value!=-5)return 10;
 rows[0].action=Action::ExternalValue;rows[0].step=1;StepTune(0,1);if(last.value!=-4)return 11;
 snapshot.pairedIds={"pair_1","pair_2"};snapshot.pairedNames={"Pair A","Pair B"};
 SyncPairExportSelection();
 if(SelectedPairExportCsv()!="pair_1,pair_2")return 12;
 pairExportSelected.erase("pair_1");
 if(SelectedPairExportCsv()!="pair_2")return 13;
 auto pb=PairListBounds();
 if(PairListColumn(pb[0]+4)!=0||PairListColumn(pb[1]+4)!=1||PairListColumn(pb[2]+4)!=2||PairListColumn(pb[3]+4)!=3)return 14;
 Row palmRow;palmRow.action=Action::HandBreastTuning;palmRow.index=0;palmRow.slider=true;palmRow.low=0;palmRow.high=150;palmRow.step=1.f;palmRow.value=85.f;
 Row offRow;offRow.action=Action::HandBreastTuning;offRow.index=1;offRow.slider=true;offRow.low=-8;offRow.high=8;offRow.step=.1f;offRow.value=0.f;
 rows={palmRow,offRow};
 StepTune(0,1);if(last.action!=Action::HandBreastTuning||last.index!=0||std::abs(last.value-86.f)>.001f||std::abs(rows[0].value-86.f)>.001f)return 15;
 StepTune(1,-1);if(last.action!=Action::HandBreastTuning||last.index!=1||std::abs(last.value+0.1f)>.001f||std::abs(rows[1].value+0.1f)>.001f)return 16;
 expanded=true;
 width=620;
 height=720;
 rows.clear();
 for(int i=0;i<200;++i){Row row;row.rowHeight=34;rows.push_back(row);}
 scroll=0;
 if(ScrollMaxOffset()<=0)return 17;
 auto bar=GetScrollbarLayout();
 if(!bar.visible||bar.trackTop!=FixedRowsEnd||bar.trackBottom!=height-66||bar.thumbTop!=bar.trackTop||bar.thumbBottom<=bar.thumbTop)return 18;
 if(!ScrollbarHit(width-10,bar.thumbTop+2)||ScrollbarHit(10,bar.thumbTop+2)||ScrollbarHit(width-10,bar.trackTop-1)||ScrollbarHit(width-10,bar.trackBottom))return 19;
 if(!BeginScrollbarPress(width-10,bar.thumbTop+2))return 20;
 const int travel=ScrollbarThumbTravel();
 if(travel<=0||!UpdateScrollbarDrag(bar.thumbTop+2+travel)||scroll!=ScrollMaxOffset())return 21;
 EndScrollbarDrag();
 if(GetScrollbarLayout().thumbBottom!=bar.trackBottom)return 22;
 if(ScrollbarScrollFromThumbTop(bar.trackTop)!=0)return 23;
 scroll=ScrollMaxOffset()/2;
 const auto mid=GetScrollbarLayout();
 if(mid.thumbTop<=mid.trackTop||mid.thumbTop>=mid.trackBottom)return 24;
 scroll=0;
 bar=GetScrollbarLayout();
 if(!BeginScrollbarPress(width-10,bar.trackBottom-1)||scroll<=0||!scrollDragging)return 25;
 EndScrollbarDrag();
 if(scrollDragging)return 26;
 std::cout << "Eight tabs, fine-step buttons and scrollbar passed.\n";
}
