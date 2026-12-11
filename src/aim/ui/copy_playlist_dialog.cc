#include "copy_playlist_dialog.h"

#include "aim/common/imgui_ext.h"
#include "aim/common/object_type.h"
#include "aim/common/resource_name.h"
#include "aim/core/application.h"
#include "aim/core/bundle_manager.h"
#include "aim/core/history_manager.h"
#include "aim/core/playlist_manager.h"
#include "imgui.h"

namespace aim {

bool CopyPlaylistDialog::Draw(Application& app) {
  ImGui::IdGuard cid("CopyPlaylistDialogContent");
  bool did_copy = false;
  bool show_popup = source_.has_value();
  if (show_popup) {
    if (ImGui::BeginDefaultPopupModal(id_.c_str(), &show_popup)) {
      ImGui::TextFmt("将“{}”复制到", source_->name);
      ImGui::SimpleDropdown("BundlePicker", new_name_.mutable_bundle_name(), bundle_names_);
      ImGui::SameLine();
      ImGui::InputText("##RelativeNameInput", new_name_.mutable_relative_name());

      ImGui::Indent();
      ImGui::AlignTextToFramePadding();
      ImGui::Text("为所有场景创建副本");
      ImGui::SameLine();
      ImGui::Checkbox("##DeepCopy", &deep_copy_);

      if (deep_copy_) {
        ImGui::Indent();

        ImGui::AlignTextToFramePadding();
        ImGui::Text("创建引用");
        ImGui::SameLine();
        ImGui::Checkbox("##AsReferences", &as_references_);
        ImGui::SameLine();
        ImGui::HelpMarker(
            "新列表中的场景有独立的名称、成绩和设置，"
            "原场景变更时也会随之更新。");

        ImGui::AlignTextToFramePadding();
        ImGui::Text("添加名称前缀*");
        ImGui::SameLine();
        ImGui::InputText("##AddPrefix", &add_prefix_);
        ImGui::SameLine();
        ImGui::HelpMarker(
            "在每个新场景名称中的资源包名称后"
            "插入此前缀。");

        ImGui::AlignTextToFramePadding();
        ImGui::Text("移除名称前缀");
        ImGui::SameLine();
        ImGui::InputText("##RemovePrefix", &remove_prefix_);
        ImGui::SameLine();
        ImGui::HelpMarker("从待复制场景的名称中移除此前缀");

        ImGui::Unindent();
      }

      ImGui::Unindent();
      ImGui::Spacing();
      if (ImGui::Button("复制")) {
        // Do copy
        CopyPlaylistOptions opts;
        opts.add_prefix = add_prefix_;
        opts.remove_prefix = remove_prefix_;
        opts.deep_copy = deep_copy_;
        opts.as_references = deep_copy_ && as_references_;
        std::optional<std::string> final_name =
            app.playlist_manager().CopyPlaylist(source_->name, new_name_.full_name(), opts);
        if (final_name) {
          new_name_ = ResourceName::Parse(*final_name);
          did_copy = app.bundle_manager().SaveDirtyBundles();
        }
        if (did_copy) {
          app.history_manager().UpdateRecentView(ObjectType::PLAYLIST, new_name_.full_name());
          app.playlist_manager().SetCurrentPlaylist(new_name_.full_name());
        }
        ImGui::CloseCurrentPopup();
        source_ = {};
      }
      ImGui::SameLine();
      if (ImGui::Button("取消")) {
        source_ = {};
        ImGui::CloseCurrentPopup();
      }
      ImGui::EndPopup();
    }
  }
  if (open_) {
    ImGui::OpenPopup(id_.c_str());
    open_ = false;
    deep_copy_ = false;
    bundle_names_ = app.bundle_manager().GetWritableBundleNames();
    new_name_ = ResourceName::Parse(source_->name);
    if (app.bundle_manager().IsBundleReadonly(new_name_.bundle_name())) {
      *new_name_.mutable_bundle_name() = app.bundle_manager().GetDefaultWritableBundleName();
    }
    *new_name_.mutable_relative_name() += " 复制";
  }
  return did_copy;
}

}  // namespace aim
