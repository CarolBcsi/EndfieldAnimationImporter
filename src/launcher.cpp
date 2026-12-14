#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <array>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <future>
#include <thread>
#include <vector>
#include <nlohmann/json.hpp>
#include "mod_folder.h"

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#include "app_data_paths.h"
#include "ui_language_preference.h"
#include "launcher_updater.h"

namespace {
namespace fs=std::filesystem;
using Locale=UiLanguagePreference::Language;
using Json=nlohmann::json;
constexpr int Browse=100, Launch=101;
constexpr auto ModuleId="local.endfield.interaction";

fs::path Path(const std::string& value){return fs::path(std::u8string(value.begin(),value.end()));}
std::string Utf8(const fs::path& path){auto bytes=path.u8string();return {bytes.begin(),bytes.end()};}
std::wstring Wide(const char* message){
 int size=MultiByteToWideChar(CP_UTF8,0,message,-1,nullptr,0);
 if(size<1)return L"啟動設定無法讀取。";
 std::wstring result(size,L'\0');
 MultiByteToWideChar(CP_UTF8,0,message,-1,result.data(),size);
 result.resize(size-1);
 return result;
}

fs::path LocalData(){
 PWSTR raw=nullptr;
 if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&raw)))
  throw std::runtime_error("無法讀取 Windows 本機資料目錄。");
 std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> location(raw,CoTaskMemFree);
 return fs::path(location.get());
}

Json ReadJson(const fs::path& path,uintmax_t limit){
 if(fs::file_size(path)>limit)throw std::runtime_error("設定檔超過大小限制。");
 std::ifstream input(path,std::ios::binary);
 return Json::parse(input);
}

fs::path EmlData(const fs::path& local){
 const DWORD size=GetEnvironmentVariableW(L"EML_DATA_ROOT",nullptr,0);
 if(!size)return local/L"EndfieldModLoader";
 std::wstring value(size,L'\0');
 const DWORD read=GetEnvironmentVariableW(L"EML_DATA_ROOT",value.data(),size);
 if(!read||read>=size)return local/L"EndfieldModLoader";
 value.resize(read);
 return fs::absolute(value);
}

bool IsGame(const fs::path& path){
 return path.is_absolute()&&_wcsicmp(path.filename().c_str(),L"Endfield.exe")==0&&fs::is_regular_file(path);
}

void SaveLauncherSettings(const fs::path& settings,const fs::path& game,bool guideSeen,bool vrMode=false,bool noNumpadMode=false){
 fs::create_directories(settings.parent_path());
 auto pending=settings;
 pending+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
 {
  std::ofstream out(pending,std::ios::binary|std::ios::trunc);
  out<<Json{{"game",Utf8(game)},{"appearance_guide_seen",guideSeen},{"vr_mode",vrMode},{"no_numpad_mode",noNumpadMode}}.dump(2);
  out.close();
  if(!out)throw std::runtime_error("無法儲存遊戲路徑。");
 }
 if(!MoveFileExW(pending.c_str(),settings.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
  fs::remove(pending);
  throw std::runtime_error("無法儲存遊戲路徑。");
 }
}

fs::path BrowseGame(HWND owner,const fs::path& game,Locale locale){
 std::array<wchar_t,32768> path{};
 OPENFILENAMEW dialog{sizeof(dialog)};
 dialog.hwndOwner=owner;
 dialog.lpstrTitle=locale==Locale::Japanese?L"ゲームの Endfield.exe を選択":locale==Locale::English?L"Select Endfield.exe":L"選擇遊戲中的 Endfield.exe";
 dialog.lpstrFilter=L"Endfield.exe\0Endfield.exe\0\0";
 const auto initial=game.parent_path();
 dialog.lpstrInitialDir=initial.empty()?nullptr:initial.c_str();
 dialog.lpstrFile=path.data();
 dialog.nMaxFile=static_cast<DWORD>(path.size());
 dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
 if(GetOpenFileNameW(&dialog))return fs::path(path.data());
 if(CommDlgExtendedError())throw std::runtime_error(locale==Locale::Japanese?"ファイル選択画面を開けません。":locale==Locale::English?"Could not open the file picker.":"無法開啟選擇遊戲視窗。");
 return {};
}

#include "standalone_launch.inc"

struct UpdateCheckState {
 std::atomic<bool> done{false};
 bool manual=false;
 bool ok=false;
 bool hasUpdate=false;
 EaiUpdater::ReleaseInfo release{};
 std::string error;
};

struct UpdateDownloadState {
 std::atomic<bool> done{false};
 std::atomic<int> progress{0};
 bool ok=false;
 fs::path stagedRoot;
 std::string version;
 std::string htmlUrl;
 std::string error;
};

struct Launcher {
 fs::path settings,languagePath,game,emlGame,official;
 Locale locale=Locale::Chinese;
 bool guideSeen=false;
 bool vrMode=false;
 bool noNumpadMode=false;
 std::future<Json> launch;
 std::shared_ptr<UpdateCheckState> updateCheck;
 std::shared_ptr<UpdateDownloadState> updateDownload;
 bool hasUpdate=false;
 EaiUpdater::ReleaseInfo latestRelease{};
 std::wstring updatedNotice;

 explicit Launcher(const fs::path& local):settings(EaiPaths::AppDataDir(local)/L"launcher.json"),
     languagePath(EaiPaths::AppDataDir(local)/L"ui-language.txt"){
  try{
   const auto eml=ReadJson(EmlData(local)/L"launcher.json",16384);
   emlGame=Path(eml.value("game_executable_path",""));
   official=Path(eml.value("official_parent",""));
  }catch(const std::exception&){}
  try{const auto data=ReadJson(settings,16384);game=Path(data.at("game").get<std::string>());guideSeen=data.value("appearance_guide_seen",false);vrMode=data.value("vr_mode",false);noNumpadMode=data.value("no_numpad_mode",false);}
  catch(const std::exception&){game=emlGame;}
  locale=UiLanguagePreference::Load(languagePath).value_or(Locale::Chinese);
 }


};

void CleanupUpdatesStaging(const fs::path& local){
 const auto updatesDir=EaiPaths::AppDataDir(local)/L"Updates";
 std::error_code ec;
 if(!fs::exists(updatesDir,ec))return;
 for(int i=0;i<10;++i){
  ec.clear();
  fs::remove_all(updatesDir,ec);
  if(!ec||!fs::exists(updatesDir,ec))break;
  Sleep(150);
 }
}

bool LaunchDetachedProcess(const fs::path& exePath,const std::wstring& args,const fs::path& workDir){
 std::wstring cmd=EaiUpdater::QuoteCmdArg(exePath.wstring());
 if(!args.empty()){cmd+=L" ";cmd+=args;}
 STARTUPINFOW si{sizeof(si)};
 PROCESS_INFORMATION pi{};
 const wchar_t* dir=workDir.empty()?nullptr:workDir.c_str();
 if(!CreateProcessW(exePath.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,dir,&si,&pi))return false;
 CloseHandle(pi.hThread);
 CloseHandle(pi.hProcess);
 return true;
}

int RunApplyUpdateMode(const fs::path& local,DWORD oldPid,const fs::path& stagedRoot,const fs::path& targetRoot,const std::wstring& newVersion){
 const Locale lang=UiLanguagePreference::Load(EaiPaths::AppDataDir(local)/L"ui-language.txt").value_or(Locale::Chinese);
 auto tr=[lang](const wchar_t* zh,const wchar_t* en,const wchar_t* ja){
  return lang==Locale::Japanese?ja:lang==Locale::English?en:zh;
 };
 if(oldPid!=0&&oldPid!=GetCurrentProcessId()){
  if(HANDLE proc=OpenProcess(SYNCHRONIZE,FALSE,oldPid)){
   WaitForSingleObject(proc,15000);
   CloseHandle(proc);
  }
  Sleep(250);
 }
 if(EaiUpdater::IsProcessRunning(L"Endfield.exe")){
  MessageBoxW(nullptr,
   tr(L"偵測到遊戲（Endfield.exe）仍在執行中，無法覆蓋更新檔案。\n請先關閉遊戲後，再重新開啟啟動器進行更新。",
      L"Endfield.exe is still running. Close the game first, then reopen the launcher to update.",
      L"ゲーム（Endfield.exe）が実行中のため更新できません。\nゲームを終了してからランチャーを再度開いて更新してください。"),
   tr(L"更新已取消",L"Update Cancelled",L"更新をキャンセルしました"),MB_OK|MB_ICONWARNING);
  LaunchDetachedProcess(targetRoot/L"EAI.Launcher.exe",L"",targetRoot);
  return 1;
 }
 std::wstring prevVer=L"previous";
 try{
  const auto manifest=ReadJson(targetRoot/L"module.json",65536);
  const auto verStr=manifest.value("version",std::string{});
  if(!verStr.empty())prevVer=Wide(verStr.c_str());
 }catch(...){}
 const auto backupDir=EaiPaths::AppDataDir(local)/L"UpdateBackup"/prevVer;
 std::string err;
 if(!EaiUpdater::ApplyStagedFiles(stagedRoot,targetRoot,err,backupDir)){
  const std::wstring msg=std::wstring(tr(
   L"自動更新寫入檔案失敗：\n",
   L"Failed to apply the update:\n",
   L"自動アップデートの適用に失敗しました：\n"))+Wide(err.c_str())+
   tr(L"\n\n是否開啟 GitHub 發布頁面手動下載？",
      L"\n\nOpen the GitHub Releases page to download manually?",
      L"\n\nGitHub のリリースページを開いて手動ダウンロードしますか？");
  if(MessageBoxW(nullptr,msg.c_str(),tr(L"更新失敗",L"Update Failed",L"更新に失敗しました"),MB_YESNO|MB_ICONERROR)==IDYES){
   ShellExecuteW(nullptr,L"open",EaiUpdater::kGithubReleasesPageUrl,nullptr,nullptr,SW_SHOWNORMAL);
  }
  LaunchDetachedProcess(targetRoot/L"EAI.Launcher.exe",L"",targetRoot);
  return 1;
 }
 LaunchDetachedProcess(targetRoot/L"EAI.Launcher.exe",L"--updated "+EaiUpdater::QuoteCmdArg(newVersion),targetRoot);
 return 0;
}
void PromptLegacyMigration(const fs::path& local){
 if(!EaiPaths::HasLegacyAppData(local))return;
 const auto newDir=EaiPaths::AppDataDir(local);
 const auto oldDir=EaiPaths::LegacyAppDataDir(local);
 auto locale=UiLanguagePreference::Load(newDir/L"ui-language.txt");
 if(!locale)locale=UiLanguagePreference::Load(oldDir/L"ui-language.txt");
 const Locale lang=locale.value_or(Locale::Chinese);
 auto tr=[lang](const wchar_t* zh,const wchar_t* en,const wchar_t* ja){
  return lang==Locale::Japanese?ja:lang==Locale::English?en:zh;
 };
 const std::wstring prompt=
  lang==Locale::Japanese
   ?(L"旧バージョンのデータフォルダーが見つかりました：\n"+oldDir.wstring()+
     L"\n\n本バージョンから、ペアアニメーション・設定・インポート済みアニメーションの保存先は以下に変更されます：\n"+newDir.wstring()+
     L"\n\n既存のデータを新しい場所へ今すぐ移行しますか？\n（「はい」を選ぶと現在の設定・ペア・アニメーション一覧を自動で移動します。ゲームを終了した状態で実行してください。）")
  :lang==Locale::English
   ?(L"Legacy EAI data was found at:\n"+oldDir.wstring()+
     L"\n\nStarting with this version, your paired animations, settings, and imported animations are stored at:\n"+newDir.wstring()+
     L"\n\nMigrate your existing data to the new folder now?\n(Choose Yes to move your settings, paired animations, and animation library. Make sure the game is closed.)")
   :(L"偵測到舊版個人資料仍位於：\n"+oldDir.wstring()+
     L"\n\n自本版本起，玩家個人的配對動畫、設定與匯入動畫改存於：\n"+newDir.wstring()+
     L"\n\n是否立即將舊資料遷移至新資料夾？\n（選「是」將自動搬移現有設定、配對動畫與動畫庫；請先確認遊戲未執行。）");
 const int choice=MessageBoxW(nullptr,prompt.c_str(),tr(L"資料目錄遷移確認",L"Data Folder Migration",L"データフォルダー移行の確認"),MB_YESNO|MB_ICONQUESTION);
 if(choice==IDYES){
  std::string err;
  if(EaiPaths::MigrateLegacyAppData(local,err)){
   const std::wstring okMsg=std::wstring(tr(L"已完成資料遷移，現在位於：\n",L"Data migration complete. Files are now stored at:\n",L"データの移行が完了しました：\n"))+newDir.wstring();
   MessageBoxW(nullptr,okMsg.c_str(),tr(L"遷移完成",L"Migration Complete",L"移行完了"),MB_OK|MB_ICONINFORMATION);
  }else{
   const std::wstring failMsg=std::wstring(tr(L"資料遷移未完成，請先關閉遊戲（Endfield.exe）後再重試。\n\n原因：",L"Data migration failed. Close the game (Endfield.exe) and try again.\n\nReason: ",L"データの移行に失敗しました。ゲーム（Endfield.exe）を終了してから再試行してください。\n\n詳細："))+Wide(err.c_str());
   MessageBoxW(nullptr,failMsg.c_str(),tr(L"遷移失敗",L"Migration Failed",L"移行に失敗しました"),MB_OK|MB_ICONERROR);
  }
  return;
 }
 const wchar_t* consequence=tr(
  L"您已選擇不遷移，這將會導致以下問題：\n\n"
  L"1. 舊資料無法讀取：EAI 現在只會讀取新路徑（%LOCALAPPDATA%\\AnimationImporter\\Endfield），您原本的配對動畫、九組快捷鍵預設、聲音／表情設定與已匯入動畫皆不會載入，進入遊戲將呈現空白預設狀態。\n"
  L"2. 啟動器設定重設：先前設定的遊戲路徑（Endfield.exe）與介面語系不會帶入。\n"
  L"3. 後續可能衝突：若先以空白狀態啟動並產生新設定，之後再遷移時，新舊設定無法直接合併（較新檔案會被移入 _MigrationBackup）。\n\n"
  L"若要恢復原有資料，請重開啟動器並選擇「是」，或手動將舊資料夾內容移至新資料夾。",
  L"You chose not to migrate. This will cause the following issues:\n\n"
  L"1. Existing data will not load: EAI now reads only from %LOCALAPPDATA%\\AnimationImporter\\Endfield. Your paired animations, Numpad presets, sound/expression settings, and imported clips in the old folder will be ignored, starting with blank defaults.\n"
  L"2. Launcher preferences reset: Your saved Endfield.exe path and UI language will not carry over.\n"
  L"3. Possible future conflicts: Creating new settings before migrating later will move colliding new files into _MigrationBackup instead of merging them.\n\n"
  L"To restore your data, reopen the launcher and choose Yes, or move the old folder contents manually.",
  L"移行しない選択をしました。これにより以下の問題が発生します：\n\n"
  L"1. 既存データが読み込まれません：EAI は今後 %LOCALAPPDATA%\\AnimationImporter\\Endfield のみを参照します。旧フォルダーのペアアニメーション、テンキープリセット、音声・表情設定、インポート済みクリップは読み込まれず、初期状態で起動します。\n"
  L"2. ランチャー設定のリセット：保存済みの Endfield.exe パスと言語設定が引き継がれません。\n"
  L"3. 後からの移行による競合：新しいフォルダーに新規設定を作った後に移行すると、重複ファイルは自動結合されず _MigrationBackup へ退避されます。\n\n"
  L"元のデータを復元するには、ランチャーを再起動して「はい」を選択するか、旧フォルダーの中身を手動で新フォルダーへ移動してください。");
 MessageBoxW(nullptr,consequence,tr(L"未遷移可能導致的問題",L"Consequences of Skipping Migration",L"移行しない場合の影響"),MB_OK|MB_ICONWARNING);
}

#include "launcher_window.inc"
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int){
 try{
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  const auto local=LocalData();
  std::wstring updatedVersion;
  int argc=0;
  if(LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc)){
   std::unique_ptr<LPWSTR,decltype(&LocalFree)> guard(argv,LocalFree);
   if(argc>=6&&wcscmp(argv[1],L"--apply-update")==0){
    const DWORD oldPid=static_cast<DWORD>(wcstoul(argv[2],nullptr,10));
    return RunApplyUpdateMode(local,oldPid,fs::path(argv[3]),fs::path(argv[4]),argv[5]);
   }
   if(argc>=3&&wcscmp(argv[1],L"--updated")==0){
    updatedVersion=argv[2];
    Sleep(350);
    CleanupUpdatesStaging(local);
   }
  }
  PromptLegacyMigration(local);
  Launcher launcher(local);
  launcher.updatedNotice=updatedVersion;
  return ShowLauncher(instance,launcher);
 }catch(const std::exception& error){
  MessageBoxW(nullptr,Wide(error.what()).c_str(),L"EndfieldAnimationImporter",MB_OK|MB_ICONERROR);
  return 1;
 }
}
