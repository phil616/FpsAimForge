#include "bundle_ui.h"

#include "absl/cleanup/cleanup.h"
#include "absl/strings/ascii.h"
#include "aim/common/files.h"
#include "aim/common/imgui_ext.h"
#include "aim/common/log.h"
#include "aim/common/mat_icons.h"
#include "aim/common/system.h"
#include "aim/core/application.h"
#include "aim/core/bundle_manager.h"
#include "aim/core/playlist_manager.h"
#include "aim/core/scenario_manager.h"
#include "aim/proto/bundle.pb.h"
#include "aim/ui/bundle_pack_update_dialog.h"
#include "imgui.h"

namespace aim {
namespace {

struct CachedBundleDetails {
  i64 num_playlists = 0;
  i64 num_scenarios = 0;
};

class AddBundlePackDialog {
 public:
  void NotifyOpen() {
    bundle_pack_name_ = "";
    popup_.Open();
  }

  std::string Draw() {
    ImGui::IdGuard cid("AddBundlePackDialogContent");
    if (!popup_.Begin()) {
      return "";
    }
    auto cleanup = absl::MakeCleanup([this]() { popup_.End(); });

    std::optional<std::string> added_name;
    ImGui::AlignTextToFramePadding();
    ImGui::Text("合集名称");
    ImGui::SameLine();
    ImGui::InputText("##BundlePackNameInput", &bundle_pack_name_);
    absl::StripAsciiWhitespace(&bundle_pack_name_);

    bool name_taken = app_.bundle_manager().GetBundlePackInfo(bundle_pack_name_).has_value();
    bool invalid_name = !bundle_pack_name_.empty() && !IsValidBundlePackName(bundle_pack_name_);
    bool is_invalid = bundle_pack_name_.empty() || name_taken || invalid_name;

    if (is_invalid) {
      ImGui::BeginDisabled();
      if (name_taken) {
        ImGui::TextFmt("合集“{}”已存在", bundle_pack_name_);
      } else if (invalid_name) {
        ImGui::Text("合集名称无效");
      }
    }

    if (ImGui::Button("添加")) {
      popup_.Close();
      return bundle_pack_name_;
    }
    if (is_invalid) {
      ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if (ImGui::Button("取消")) {
      popup_.Close();
    }

    return "";
  }

 private:
  Application& app_ = GetUiApp();
  std::string bundle_pack_name_;
  ImGui::Popup popup_{"AddBundlePackDialog"};
};

class AddBundleDialog {
 public:
  explicit AddBundleDialog(const std::string& id) : popup_(id) {}

  void NotifyOpen(std::optional<std::string> bundle_to_copy) {
    bundle_to_copy_ = bundle_to_copy;
    bundle_name_ = "";
    popup_.Open();
  }

  std::optional<std::string> Draw(Application& app) {
    ImGui::IdGuard cid("AddBundleDialogContent");
    if (!popup_.Begin()) {
      return {};
    }

    std::optional<std::string> added_name;
    ImGui::AlignTextToFramePadding();
    ImGui::Text("资源包名称");
    ImGui::SameLine();
    ImGui::InputText("##BundleNameInput", &bundle_name_);

    bool name_taken = app.bundle_manager().GetBundleInfo(bundle_name_).has_value();
    bool is_valid = IsValidBundleName(bundle_name_) && !name_taken;

    if (!is_valid) {
      ImGui::BeginDisabled();
    }

    if (!bundle_name_.empty() && !is_valid) {
      if (name_taken) {
        ImGui::TextFmt("资源包“{}”已存在", bundle_name_);
      } else {
        ImGui::TextFmt("资源包名称“{}”无效，只能包含英文字母、数字和下划线",
                       bundle_name_);
      }
    }

    if (ImGui::Button(bundle_to_copy_ ? "复制" : "添加")) {
      BundleInfo info;
      info.set_bundle_name(bundle_name_);
      app.bundle_manager().UpdateBundleInfo(info);

      if (bundle_to_copy_) {
        app.bundle_manager().CopyBundle(*bundle_to_copy_, bundle_name_);
      }

      added_name = bundle_name_;
      popup_.Close();
    }
    if (!is_valid) {
      ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if (ImGui::Button("取消")) {
      popup_.Close();
    }

    popup_.End();
    return added_name;
  }

 private:
  std::string bundle_name_;
  std::optional<std::string> bundle_to_copy_;
  ImGui::Popup popup_;
};

class UpdateBundlePackInfoDialog {
 public:
  explicit UpdateBundlePackInfoDialog(const BundlePackInfo& info)
      : original_info_(info), info_(info) {
    popup_.Open();
  }

  void Draw() {
    ImGui::IdGuard cid("UpdateBundlePack");
    notification_popup_.Draw();
    if (!popup_.BeginModal()) {
      return;
    }
    auto cleanup = absl::MakeCleanup([this]() { popup_.End(); });

    ImGui::AlignTextToFramePadding();
    ImGui::Text("合集名称");
    ImGui::SameLine();
    ImGui::InputText("##BundlePackNameInput", info_.mutable_bundle_pack_name());

    ImGui::AlignTextToFramePadding();
    ImGui::Text("URL");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::InputText("##UrlInput", info_.mutable_source_url());
    absl::StripAsciiWhitespace(info_.mutable_source_url());

    std::string repo_name = GetGithubRepoNameFromUrl(info_.source_url());
    if (!repo_name.empty()) {
      ImGui::InputBool("自动检查更新",
                       PROTO_BOOL_FIELD(BundlePackInfo, &info_, automatically_check_for_updates));
    } else {
      info_.clear_automatically_check_for_updates();
    }

    ImGui::InputBool("已归档", PROTO_BOOL_FIELD(BundlePackInfo, &info_, archived));
    ImGui::SameLine();
    ImGui::HelpMarker("此合集将不会加载");

    ImGui::SpacedSeparator();

    if (ImGui::Button("保存")) {
      std::string error_msg = Save();
      if (!error_msg.empty()) {
        notification_popup_.NotifyOpen(error_msg);
      } else {
        popup_.Close();
      }
    }
    ImGui::SameLine();
    if (ImGui::Button("取消")) {
      popup_.Close();
    }
  }

 private:
  std::string Save() {
    absl::StripAsciiWhitespace(info_.mutable_bundle_pack_name());
    if (info_.bundle_pack_name().empty()) {
      return "请输入名称";
    }
    if (!IsValidBundlePackName(info_.bundle_pack_name())) {
      return "合集名称无效";
    }
    if (!info_.source_url().empty() && !IsValidBrowserUrl(info_.source_url())) {
      return "请输入以 http:// 或 https:// 开头的有效网址";
    }

    bool name_changed = original_info_.bundle_pack_name() != info_.bundle_pack_name();
    if (name_changed) {
      auto existing_pack = app_.bundle_manager().GetBundlePackInfo(info_.bundle_pack_name());
      if (existing_pack) {
        return std::format("合集“{}”已存在", info_.bundle_pack_name());
      }
      auto base_path = app_.file_system().GetUserDataPath("bundles");
      auto source_file =
          ResolveFileUnderDirectory(base_path, original_info_.bundle_pack_name() + ".pack.bin");
      auto target_file =
          ResolveFileUnderDirectory(base_path, info_.bundle_pack_name() + ".pack.bin");
      if (!target_file) {
        return "合集名称无效";
      }
      if (source_file && PathExists(*source_file)) {
        std::error_code ec;
        std::filesystem::rename(*source_file, *target_file, ec);
        if (ec) {
          return "无法重命名已有的资源包文件";
        }
      }
    }
    std::string old_name_to_delete = name_changed ? original_info_.bundle_pack_name() : "";
    app_.bundle_manager().UpdateBundlePackInfo(info_, old_name_to_delete);
    if (info_.archived() != original_info_.archived()) {
      app_.bundle_manager().LoadBundlesFromDisk();
    }
    return "";
  }

  Application& app_ = GetUiApp();
  const BundlePackInfo original_info_;
  BundlePackInfo info_;
  ImGui::Popup popup_{"UpdateBundlePackPopup"};
  ImGui::NotificationPopup notification_popup_{"Notification"};
};

class BundleUiComponentImpl : public BundleUiComponent {
 public:
  explicit BundleUiComponentImpl(UiScreen& screen) : screen_(screen), app_(screen.app()) {}

  void Show() override {
    ImGui::IdGuard cid("BundleUiComponent");

    auto to_delete = delete_confirmation_dialog_.Draw("删除");
    if (to_delete) {
      screen_.app().bundle_manager().DeleteBundle(*to_delete);
      selected_bundle_name_ = "";
    }

    std::vector<std::string> updated_bundle_packs;
    bundle_pack_update_dialog_->Draw(&updated_bundle_packs);

    auto added_name = add_dialog_.Draw(app_);
    if (added_name) {
      selected_bundle_name_ = *added_name;
    }

    float char_x = ImGui::GetDefaultCharSizeX();
    float default_list_width = char_x * 20;
    float default_content_width = char_x * 40;
    ImGuiTableFlags flags = ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_Resizable |
                            ImGuiTableFlags_BordersInnerV;
    if (ImGui::BeginTable("BundleColumns", 4, flags)) {
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, char_x * 20);
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, default_content_width);
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, char_x * 20);
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

      ImGui::TableNextColumn();

      ImGui::Spacing();

      if (ImGui::Button(std::format("{} 资源包", icons::kAdd))) {
        add_dialog_.NotifyOpen({});
      }

      ImGui::SpacedSeparator();

      ImGui::BeginChild("BundleListColumn");
      DrawBundlesList();
      ImGui::EndChild();

      ImGui::TableNextColumn();
      DrawBundleRightPanel();

      ImGui::TableNextColumn();
      DrawBundlePackList();

      ImGui::TableNextColumn();
      DrawBundlePackRightPanel();

      ImGui::EndTable();
    }
  }

 private:
  void DrawBundlePackList() {
    ImGui::IdGuard cid("BundlePackList");

    auto added_name = add_pack_dialog_.Draw();
    if (!added_name.empty()) {
      selected_bundle_pack_name_ = added_name;
      BundlePackInfo info;
      info.set_bundle_pack_name(added_name);
      app_.bundle_manager().UpdateBundlePackInfo(info);
    }

    ImGui::Spacing();
    if (ImGui::Button(std::format("{} 合集", icons::kAdd))) {
      add_pack_dialog_.NotifyOpen();
    }
    ImGui::SpacedSeparator();

    ImGui::BeginChild("BundlePackListColumn");
    ImGui::LoopId loop_id;
    for (const std::string& bundle_pack : app_.bundle_manager().GetBundlePackNames()) {
      auto id_guard = loop_id.Get();
      if (ImGui::Selectable(" " + bundle_pack, bundle_pack == selected_bundle_pack_name_)) {
        selected_bundle_pack_name_ = bundle_pack;
      }
    }
    ImGui::EndChild();
  }

  void DrawBundlePackRightPanel() {
    ImGui::IdGuard cid("BundlePackRightPanel");
    auto to_delete = delete_pack_confirmation_dialog_.Draw("删除");
    if (to_delete) {
      app_.bundle_manager().DeleteBundlePack(*to_delete);
      selected_bundle_pack_name_ = kDefaultBundlePackName;
    };
    if (update_bundle_pack_info_dialog_) {
      update_bundle_pack_info_dialog_->Draw();
    }
    auto pack = app_.bundle_manager().GetBundlePackInfo(selected_bundle_pack_name_);
    if (!pack) {
      return;
    }
    const bool is_default_pack = selected_bundle_pack_name_ == kDefaultBundlePackName;
    BundlePackInfo info = *pack;
    bool open_edit = false;
    ImGui::AlignTextToFramePadding();
    ImGui::TextFmt("合集名称：{}", info.bundle_pack_name());

    ImGui::AlignTextToFramePadding();
    ImGui::Text("URL");
    ImGui::SameLine();
    float open_icon_right_size = ImGui::GetDefaultCharSizeX() * 2.1;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - open_icon_right_size);
    ImGui::InputText("##UrlInput", info.mutable_source_url(), ImGuiInputTextFlags_ReadOnly);
    ImGui::SameLine();
    bool valid_url = IsValidBrowserUrl(info.source_url());
    if (!valid_url) {
      ImGui::BeginDisabled();
    }
    if (ImGui::IconButton(icons::kOpenInNew)) {
      OpenUrlInBrowser(info.source_url());
    }
    if (!valid_url) {
      ImGui::EndDisabled();
    } else {
      ImGui::HelpTooltip("在浏览器中打开链接");
    }

    std::string repo_name = GetGithubRepoNameFromUrl(info.source_url());
    if (!repo_name.empty()) {
      if (ImGui::InputBool(
              "自动检查更新",
              PROTO_BOOL_FIELD(BundlePackInfo, &info, automatically_check_for_updates))) {
        open_edit = true;
      }
    }

    if (ImGui::InputBool("已归档", PROTO_BOOL_FIELD(BundlePackInfo, &info, archived))) {
      open_edit = true;
    }
    ImGui::SameLine();
    ImGui::HelpMarker("此合集将不会加载");

    if (info.bundle_names_size() > 0) {
      ImGui::Text("资源包");
      ImGui::Indent();
      for (const std::string& bundle_name : info.bundle_names()) {
        ImGui::Text(bundle_name);
      }
      ImGui::Unindent();
    }

    ImGui::SpacedSeparator();

    if (ImGui::Button(std::format("{} 编辑", icons::kEdit))) {
      open_edit = true;
    }

    if (!info.source_url().empty()) {
      if (ImGui::Button(std::format("{} 下载更新", icons::kDownload))) {
        BundlePackUpdateDialog::Item item;
        item.bundle_pack_name = info.bundle_pack_name();
        item.url = info.source_url();
        bundle_pack_update_dialog_->NotifyOpen({item});
      }
    }
    DrawOpenBundlesFolderButton();

    ImGui::SpacedSeparator();

    if (is_default_pack) {
      if (ImGui::Button(std::format("{} 还原默认合集", icons::kRefresh))) {
        auto src_dir = app_.file_system().GetBasePath("resources/bundles");
        auto dest_dir = app_.file_system().GetUserDataPath("bundles");
        if (!src_dir.empty() && !dest_dir.empty()) {
          auto src_pack_path = src_dir / kDefaultBundlePackFilename;
          auto dest_pack_path = dest_dir / kDefaultBundlePackFilename;
          if (PathExists(src_pack_path)) {
            std::error_code ec;
            std::filesystem::copy(src_pack_path,
                                  dest_pack_path,
                                  std::filesystem::copy_options::overwrite_existing,
                                  ec);
            if (ec) {
              Logger::get()->warn("无法还原默认合集：{}", ec.message());
            } else {
              app_.bundle_manager().LoadBundlesFromDisk();
            }
          }
        }
      }
      ImGui::SameLine();
      ImGui::HelpMarker("已将 Default.pack.bin 还原为程序自带的版本。");
    } else {
      if (ImGui::Button(std::format("{} 删除", icons::kDelete))) {
        delete_pack_confirmation_dialog_.NotifyOpen(
            std::format("删除“{}”？", info.bundle_pack_name()), info.bundle_pack_name());
      }
    }

    if (open_edit) {
      update_bundle_pack_info_dialog_ = std::make_unique<UpdateBundlePackInfoDialog>(info);
    }
  }

  void DrawBundleRightPanel() {
    if (!selected_bundle_name_.empty()) {
      DrawSelectedBundle();
    }
  }

  void DrawOpenBundlesFolderButton() {
    if (ImGui::Button(std::format("{} 文件夹", icons::kOpenInNew))) {
      OpenFolderInExplorer(app_.file_system().GetUserDataPath("bundles"));
    }
    ImGui::HelpTooltip("在文件管理器中打开资源包文件夹");
  }

  void DrawSelectedBundle() {
    auto maybe_bundle_info = app_.bundle_manager().GetBundleInfo(selected_bundle_name_);
    if (!maybe_bundle_info) {
      ImGui::Text("找不到资源包：%s", selected_bundle_name_.c_str());
      return;
    }
    BundleInfo info = *maybe_bundle_info;
    LoadedBundleDetails details =
        app_.bundle_manager().GetLoadedBundleDetails(selected_bundle_name_);

    ImGui::Text("资源包名称：%s", selected_bundle_name_.c_str());

    bool need_update = false;
    bool reload_bundles_from_disk = false;

    if (selected_bundle_name_ == kUserBundleName) {
      // Force user bundle being writable if necessary.
      if (info.readonly()) {
        info.set_readonly(false);
        need_update = true;
      }
    } else {
      bool readonly = info.readonly();
      ImGui::AlignTextToFramePadding();
      ImGui::Text("只读");
      ImGui::SameLine();
      if (ImGui::Checkbox("##ReadonlyInput", &readonly)) {
        info.set_readonly(readonly);
        need_update = true;
      }

      bool archived = info.archived();
      ImGui::AlignTextToFramePadding();
      ImGui::Text("已归档");
      ImGui::SameLine();
      if (ImGui::Checkbox("##ArchivedInput", &archived)) {
        info.set_archived(archived);
        need_update = true;
        reload_bundles_from_disk = true;
      }
      ImGui::SameLine();
      ImGui::HelpMarker("此资源包将不会加载");
    }

    ImGui::SpacedSeparator();

    CachedBundleDetails cached_details = GetBundleDetails(selected_bundle_name_);
    ImGui::TextFmt("{} 个场景", cached_details.num_scenarios);
    if (cached_details.num_playlists > 0) {
      ImGui::TextFmt("{} 个训练列表", cached_details.num_playlists);
    }

    bool can_delete = details.loaded_from_file || details.loaded_from_bundle_pack.empty();
    if (details.bundle_packs.size() > 0) {
      ImGui::SpacedSeparator();
      if (can_delete) {
        ImGui::TextFmt("来自资源包文件“{}.bundle.json”", selected_bundle_name_);
      } else {
        ImGui::TextFmt("来自合集“{}”", details.loaded_from_bundle_pack);
      }

      ImGui::SpacedSeparator();
      ImGui::AlignTextToFramePadding();
      ImGui::TextFmt("指定的合集：{}", info.bundle_pack_name());
      if (!info.bundle_pack_name().empty()) {
        ImGui::SameLine();
        if (ImGui::ClearButton("ClearExplicitBundlePack")) {
          info.clear_bundle_pack_name();
          need_update = true;
        }
      }
      ImGui::SameLine();
      ImGui::HelpMarker(
          "当多个合集中有同名资源包时，可在此指定来源。"
          "只从指定的合集或单独的 "
          "bundle.json 文件加载。");

      if (details.bundle_packs.size() > 0) {
        ImGui::Text("指定来源合集");
        ImGui::Indent();
        ImGui::LoopId loop_id;
        for (const std::string& pack : details.bundle_packs) {
          auto lid = loop_id.Get();
          if (ImGui::Button(pack)) {
            info.set_bundle_pack_name(pack);
            need_update = true;
          }
        }
        ImGui::Unindent();
      }
    }

    ImGui::SpacedSeparator();

    if (ImGui::Button(std::format("{} 复制", icons::kContentCopy))) {
      add_dialog_.NotifyOpen(selected_bundle_name_);
    }
    DrawOpenBundlesFolderButton();

    ImGui::SpacedSeparator();

    if (can_delete) {
      if (ImGui::Button(
              std::format("{} 删除“{}.bundle.json”", icons::kDelete, selected_bundle_name_))) {
        delete_confirmation_dialog_.NotifyOpen(std::format("删除“{}”？", selected_bundle_name_),
                                               selected_bundle_name_);
      }
    } else {
      ImGui::TextFmt("来自合集“{}”", details.loaded_from_bundle_pack);
    }

    if (need_update) {
      app_.bundle_manager().UpdateBundleInfo(info);
    }
    if (reload_bundles_from_disk) {
      app_.bundle_manager().LoadBundlesFromDisk();
    }
  }

  void DrawBundlesList() {
    ImGui::LoopId loop_id;
    auto bundle_infos = app_.bundle_manager().GetBundleInfos();
    for (const BundleInfo& bundle : bundle_infos) {
      auto id_guard = loop_id.Get();
      if (ImGui::Selectable(bundle.bundle_name().c_str(),
                            bundle.bundle_name() == selected_bundle_name_)) {
        selected_bundle_name_ = bundle.bundle_name();
      }
      if (bundle.archived()) {
        ImGui::SameLine();
        ImGui::Text("%s", icons::kArchive);
        ImGui::HelpTooltip("已归档", 0.5);
      } else if (bundle.readonly()) {
        ImGui::SameLine();
        ImGui::Text("%s", icons::kEditOff);
        ImGui::HelpTooltip("只读", 0.5);
      }

      const LoadedBundleDetails& details =
          app_.bundle_manager().GetLoadedBundleDetails(bundle.bundle_name());
      bool can_delete = details.loaded_from_file || details.loaded_from_bundle_pack.empty();
      if (can_delete) {
        ImGui::SameLine();
        ImGui::Text("%s", icons::kTextSnippet);
        ImGui::HelpTooltip(
            std::format("已从“{}.bundle.json”加载资源包", bundle.bundle_name()), 0.5);
      }
    }
  }

  CachedBundleDetails GetBundleDetails(const std::string& bundle_name) {
    auto it = bundle_details_map_.find(bundle_name);
    if (it != bundle_details_map_.end()) {
      return it->second;
    }

    CachedBundleDetails& details = bundle_details_map_[bundle_name];
    std::string bundle_name_prefix = bundle_name + " ";
    for (const std::string& name : *app_.playlist_manager().playlist_names()) {
      if (name.starts_with(bundle_name_prefix)) {
        details.num_playlists++;
      }
    }
    for (const std::string& name : *app_.scenario_manager().scenario_names()) {
      if (name.starts_with(bundle_name_prefix)) {
        details.num_scenarios++;
      }
    }
    return details;
  }

  UiScreen& screen_;
  Application& app_;

  ImGui::ConfirmationDialog<std::string> delete_confirmation_dialog_{"DeleteConfirmationDialog"};
  ImGui::ConfirmationDialog<std::string> delete_pack_confirmation_dialog_{
      "DeletePackConfirmationDialog"};
  std::string selected_bundle_name_ = "AF";
  std::string selected_bundle_pack_name_ = kDefaultBundlePackName;
  AddBundleDialog add_dialog_{"AddBundleDialog"};
  AddBundlePackDialog add_pack_dialog_;
  std::unordered_map<std::string, CachedBundleDetails> bundle_details_map_;
  std::unique_ptr<BundlePackUpdateDialog> bundle_pack_update_dialog_ =
      CreateBundlePackUpdateDialog();
  std::unique_ptr<UpdateBundlePackInfoDialog> update_bundle_pack_info_dialog_;
};

}  // namespace

std::unique_ptr<BundleUiComponent> CreateBundleUiComponent(UiScreen* screen) {
  return std::make_unique<BundleUiComponentImpl>(*screen);
}

}  // namespace aim
