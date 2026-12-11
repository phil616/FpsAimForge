#include "settings_screen.h"

#include <format>
#include <functional>

#include "SDL3/SDL.h"  // IWYU pragma: keep
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "aim/audio/sound_manager.h"
#include "aim/common/field.h"
#include "aim/common/files.h"
#include "aim/common/imgui_ext.h"
#include "aim/common/mat_icons.h"
#include "aim/common/proto_util.h"
#include "aim/common/search.h"
#include "aim/common/system.h"
#include "aim/common/util.h"
#include "aim/core/application.h"
#include "aim/core/displays.h"
#include "aim/core/settings_manager.h"
#include "aim/proto/common.pb.h"
#include "aim/ui/crosshair_editor_screen.h"
#include "aim/ui/theme_editor_screen.h"
#include "imgui.h"
#include "imgui/misc/cpp/imgui_stdlib.h"

namespace aim {
namespace {

constexpr const char* kPresentModeHelpText = R"AIMS(
For high refresh rate monitors try IMMEDIATE. If you see screen tearing use MAILBOX.

IMMEDIATE:
  Renders directly to the screen without waiting. Offers the lowest input latency, but can cause noticeable screen tearing.

MAILBOX:
  Updates the screen at your monitor's refresh rate using the latest completed frame. Delivers smooth, tear-free visuals with low latency, but increases GPU load.

VSYNC:
  Syncs rendering directly to your monitor's refresh rate. Eliminates screen tearing and saves power, but can introduce input lag and frame stutter if performance drops.
)AIMS";

inline const std::vector<std::pair<ScenarioSettingsStoreType, std::string>>
    kScenarioSettingsStoreTypes{
        {ScenarioSettingsStoreType::STORE_GLOBALLY, "全局"},
        {ScenarioSettingsStoreType::STORE_PER_SCENARIO, "场景"},
    };

class SoundInputDialog {
 public:
  void NotifyOpen(std::string* sound_name_out, Application& app) {
    sound_name_out_ = sound_name_out;
    sound_names_ = app.sound_manager().ListSounds();
    popup_.Open();
    search_text_ = "";
  }

  bool Draw(Application& app) {
    if (sound_name_out_ == nullptr) {
      return false;
    }
    ImGui::IdGuard cid("SoundInputDialogContent");
    bool selected = false;
    if (popup_.Begin()) {
      float char_x = ImGui::GetDefaultCharSizeX();
      ImGui::SetNextItemWidth(char_x * 40);
      ImGui::InputTextWithHint("##SearchInput", icons::kSearch, &search_text_);

      ImGui::SpacedSeparator();
      float max_height = ImGui::GetIO().DisplaySize.y * 0.4f;
      ImGui::BeginChild("SoundsContent", ImVec2(0, max_height));

      // auto search_words = GetSearchWords(search_text_);

      ImGui::LoopId loop_id;
      for (const std::string& sound_name : sound_names_) {
        if (FuzzyMatch(sound_name, search_text_)) {
          auto lid = loop_id.Get();

          if (ImGui::Button(icons::kPlayArrow)) {
            SoundItem item;
            item.set_name(sound_name);
            app.sound_manager().LoadAndPlaySound(item);
          }
          ImGui::SameLine();
          if (ImGui::Button(sound_name)) {
            *sound_name_out_ = sound_name;
            selected = true;
            popup_.Close();
          }
        }
      }

      ImGui::EndChild();
      ImGui::SpacedSeparator();

      if (ImGui::Button("取消")) {
        popup_.Close();
      }

      popup_.End();
    }
    return selected;
  }

 private:
  ImGui::Popup popup_{"SoundInputDialog"};
  std::string* sound_name_out_ = nullptr;
  std::vector<std::string> sound_names_;
  std::string search_text_;
};

struct KeybindItem {
  std::string label;
  std::string help_text;
  KeyMapping* mapping;
  int is_capturing_index = 0;
};

const std::vector<std::pair<PresentMode, std::string>> kPresentModes{
    {PresentMode::PRESENT_MODE_IMMEDIATE, "立即呈现"},
    {PresentMode::PRESENT_MODE_VSYNC, "垂直同步"},
    {PresentMode::PRESENT_MODE_MAILBOX, "邮箱模式"},
};

const std::vector<std::pair<MsaaLevel, std::string>> kMsaaLevels{
    {MsaaLevel::MSAA_LEVEL_2X, "2x"},
    {MsaaLevel::MSAA_LEVEL_4X, "4x"},
    {MsaaLevel::MSAA_LEVEL_8X, "8x"},
    {MsaaLevel::MSAA_LEVEL_OFF, "禁用"},
};

const char* kQuickSettingsHelpText =
    "按住此键打开快捷设置，松开后关闭。"
    "按住时可用滚轮调整鼠标灵敏度。";
const char* kAdjustCrosshairSizeHelpText =
    "按住此键并滚动滚轮可调整准星大小。";
const char* kAdjustHealthBarSizeHelpText =
    "按住此键并滚动滚轮可调整血条大小。";

class SettingsScreen : public UiScreen {
 public:
  explicit SettingsScreen(const std::string& scenario_id)
      : UiScreen(), updater_(app_.settings_manager().CreateUpdater()), scenario_id_(scenario_id) {
    theme_names_ = app_.settings_manager().ListThemes();
    crosshair_names_ = app_.settings_manager().ListCrosshairs();
    Settings settings = app_.settings_manager().GetCurrentSettings();
    has_cm360_override_ = !updater_.settings.default_cm_per_360s().empty();
    if (has_cm360_override_) {
      cm360s_text_ = FloatsToCommaSeparatedList(updater_.settings.default_cm_per_360s());
    }

    keybind_items_ = {
        {"开火", "", updater_.settings.mutable_keybinds()->mutable_fire()},
        {"重新开始场景", "", updater_.settings.mutable_keybinds()->mutable_restart_scenario()},
        {"下一个场景", "", updater_.settings.mutable_keybinds()->mutable_next_scenario()},
        {"编辑场景", "", updater_.settings.mutable_keybinds()->mutable_edit_scenario()},
        {"快捷设置",
         kQuickSettingsHelpText,
         updater_.settings.mutable_keybinds()->mutable_quick_settings()},
        {"快捷节拍器", "", updater_.settings.mutable_keybinds()->mutable_quick_metronome()},
        {"调整准星大小",
         kAdjustCrosshairSizeHelpText,
         updater_.settings.mutable_keybinds()->mutable_adjust_crosshair_size()},
        {"调整血条大小",
         kAdjustHealthBarSizeHelpText,
         updater_.settings.mutable_keybinds()->mutable_adjust_health_bar_size()},
        {"向左平移", "", updater_.settings.mutable_keybinds()->mutable_left()},
        {"向右平移", "", updater_.settings.mutable_keybinds()->mutable_right()},
        {"向前移动", "", updater_.settings.mutable_keybinds()->mutable_forward()},
        {"向后移动", "", updater_.settings.mutable_keybinds()->mutable_back()},
    };
  }

 protected:
  void DrawSettings() {
    debug_info_dialog_.Draw(/* can_set= */ false);
    if (!ImGui::BeginTabBar("SettingsTabBar")) {
      return;
    }
    if (ImGui::BeginTabItem("设置")) {
      ImGui::Spacing();
      ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("cm/360")
                            .set_step(1, 5)
                            .set_width(char_x_ * 9)
                            .set_min(1)
                            .set_default(35),
                        PROTO_FLOAT_FIELD(Settings, &updater_.settings, cm_per_360));
      ImGui::SameLine();
      ImGui::HelpMarker("训练中按住 S 并滚动滚轮即可调整");

      ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("DPI")
                            .set_step(100, 200)
                            .set_width(char_x_ * 10)
                            .set_min(100)
                            .set_default(800),
                        PROTO_FLOAT_FIELD(Settings, &updater_.settings, dpi));

      ImGui::SpacedSeparator();

      ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("渲染帧率上限")
                            .set_default(1200)
                            .set_step(10, 100)
                            .set_width(char_x_ * 10)
                            .set_min(10),
                        PROTO_FLOAT_FIELD(Settings, &updater_.settings, max_render_fps));
      ImGui::SameLine();
      ImGui::HelpMarker(
          "状态更新和事件轮询独立于帧率。可将上限设为"
          "显示器刷新率的两倍，以减少画面撕裂。");

      ImGui::AlignTextToFramePadding();
      ImGui::Text("画面呈现模式");
      ImGui::SameLine();
      PresentMode present_mode = updater_.settings.present_mode();
      ImGui::SimpleTypeDropdown("GpuPresentModes", &present_mode, kPresentModes, char_x_ * 10);
      updater_.settings.set_present_mode(present_mode);
      ImGui::SameLine();
      ImGui::HelpMarker(kPresentModeHelpText);

      ImGui::AlignTextToFramePadding();
      ImGui::Text("MSAA");
      ImGui::SameLine();
      MsaaLevel msaa_level = updater_.settings.msaa_level();
      if (msaa_level == MsaaLevel::MSAA_LEVEL_UNKNOWN) {
        msaa_level = app_.GetCurrentMsaaLevel();
      }
      ImGui::SimpleTypeDropdown("MsaaLevels", &msaa_level, kMsaaLevels, char_x_ * 9);
      updater_.settings.set_msaa_level(msaa_level);
      ImGui::SameLine();
      ImGui::HelpMarker("多重采样抗锯齿的采样数");
      ImGui::SameLine();
      ImGui::TextDisabled("需重启");

      bool has_explicit_display = !updater_.settings.explicit_display_name().empty();
      ImGui::InputBool("选择显示器", CreateBoolField(&has_explicit_display));
      if (has_explicit_display) {
        if (!read_display_names_) {
          read_display_names_ = true;
          auto displays = ListDisplays();
          for (const auto& display : displays) {
            display_names_.push_back(display.name);
          }
        }
        if (!display_names_.empty()) {
          std::string& display_name = *updater_.settings.mutable_explicit_display_name();
          if (display_name.empty()) {
            display_name = display_names_[0];
          }
          ImGui::SameLine();
          ImGui::SimpleDropdown(
              "##DisplayNameDropdown", &display_name, display_names_, char_x_ * 30);
          ImGui::SameLine();
          ImGui::TextDisabled("需重启");
        }
      } else {
        updater_.settings.clear_explicit_display_name();
        ImGui::SameLine();
        ImGui::HelpMarker("默认使用系统设置的主显示器，重启后生效。");
      }

      ImGui::SpacedSeparator();

      ImGui::AlignTextToFramePadding();
      ImGui::Text("主题");
      ImGui::SameLine();
      ImGui::SimpleDropdown(
          "ThemeDropdown", updater_.settings.mutable_theme_name(), theme_names_, char_x_ * 20);
      ImGui::SameLine();
      if (ImGui::Button(std::format("{}##EditThemes", icons::kEdit))) {
        PushNextScreen(CreateThemeEditorScreen());
      }
      ImGui::HelpTooltip("打开主题编辑器");

      ImGui::AlignTextToFramePadding();
      ImGui::Text("准星");
      ImGui::SameLine();
      bool crosshair_opened = false;
      ImGui::SimpleDropdown("CrosshairDropdown",
                            updater_.settings.mutable_current_crosshair_name(),
                            crosshair_names_,
                            char_x_ * 15,
                            nullptr,
                            &crosshair_opened);
      if (crosshair_opened) {
        crosshair_names_ = app_.settings_manager().ListCrosshairs();
      }
      ImGui::SameLine();
      if (ImGui::Button(std::format("{}##EditCrosshairs", icons::kEdit))) {
        PushNextScreen(CreateCrosshairEditorScreen());
      }
      ImGui::HelpTooltip("打开准星编辑器");
      ImGui::SameLine();
      if (ImGui::Button(std::format("{}##EditCrosshairColor", icons::kPalette))) {
        ThemeEditorOptions opts;
        opts.selected_theme = updater_.settings.theme_name();
        PushNextScreen(CreateThemeEditorScreen(opts));
      }
      ImGui::HelpTooltip(
          "编辑当前主题的准星颜色。准星颜色"
          "随主题保存。");

      ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("准星大小")
                            .set_min(0.1)
                            .set_step(0.1, 1)
                            .set_default(15)
                            .set_width(char_x_ * 9),
                        PROTO_FLOAT_FIELD(Settings, &updater_.settings, crosshair_size));
      ImGui::SameLine();
      ImGui::HelpMarker("训练中按住 C 并滚动滚轮即可调整");

      ImGui::SpacedSeparator();

      ImGui::InputBool("按场景保存设置",
                       InvertBoolField(PROTO_BOOL_FIELD(
                           Settings, &updater_.settings, disable_per_scenario_settings)));

      ImGui::InputBool("跟枪时自动按住开火键",
                       PROTO_BOOL_FIELD(Settings, &updater_.settings, auto_hold_tracking));

      ImGui::SpacedSeparator();

      ImGui::InputBool(
          "点击后开始训练",
          InvertBoolField(PROTO_BOOL_FIELD(Settings, &updater_.settings, disable_click_to_start)));

      ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("开始前倒计时")
                            .set_min(0.01)
                            .set_is_optional()
                            .set_default(0.4)
                            .set_step(0.01, 0.1)
                            .set_width(char_x_ * 10),
                        PROTO_FLOAT_FIELD(Settings, &updater_.settings, start_countdown_time));
      ImGui::SameLine();
      ImGui::HelpMarker("每次开始场景前显示倒计时");

      ImGui::SpacedSeparator();
      ImGui::InputBool("启用节拍器",
                       PROTO_BOOL_FIELD(Settings, &updater_.settings, enable_metronome));
      ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("节拍器速度（BPM）")
                            .set_min(0)
                            .set_zero_is_unset()
                            .set_step(1, 5)
                            .set_width(char_x_ * 10),
                        PROTO_FLOAT_FIELD(Settings, &updater_.settings, metronome_bpm));
      ImGui::SameLine();
      ImGui::HelpMarker("训练中按住 B 并滚动滚轮即可调整");

      ImGui::SpacedSeparator();

      ImGui::InputBool(
          "显示血条",
          PROTO_BOOL_FIELD(HealthBarSettings, updater_.settings.mutable_health_bar(), show));
      if (updater_.settings.health_bar().show()) {
        ImGui::Indent();

        ImGui::InputBool(
            "仅在受损时显示",
            PROTO_BOOL_FIELD(
                HealthBarSettings, updater_.settings.mutable_health_bar(), only_damaged));

        ImGui::InputFloat(
            ImGui::InputFloatParams::WithLabelAsId("大小")
                .set_min(0.1)
                .set_max(3.0)
                .set_step(0.1, 1)
                .set_default(1)
                .set_width(char_x_ * 9),
            PROTO_FLOAT_FIELD(HealthBarSettings, updater_.settings.mutable_health_bar(), size));
        ImGui::SameLine();
        ImGui::HelpMarker("训练中按住 H 并滚动滚轮即可调整");

        ImGui::Unindent();
      }

      ImGui::SpacedSeparator();

      ImGui::InputBool("禁用回放",
                       PROTO_BOOL_FIELD(Settings, &updater_.settings, disable_replays));

      ImGui::SpacedSeparator();

      auto* movement = updater_.settings.mutable_movement();
      ImGui::InputBool("允许移动",
                       PROTO_BOOL_FIELD(MovementSettings, movement, enable_movement));
      ImGui::SameLine();
      ImGui::HelpMarker("使用 WASD 等移动键移动相机。移动不影响计分。");

      ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("移动速度倍率")
                            .set_step(0.01, .1)
                            .set_width(char_x_ * 9)
                            .set_is_optional()
                            .set_min(0.01)
                            .set_default(1),
                        PROTO_FLOAT_FIELD(MovementSettings, movement, speed_multiplier));

      if (IsDefaultInstance(*movement)) {
        updater_.settings.clear_movement();
      }

      ImGui::SpacedSeparator();

      if (ImGui::Button(std::format("{} 文件夹", icons::kOpenInNew))) {
        OpenFolderInExplorer(app_.file_system().GetUserDataPath());
      }
      ImGui::HelpTooltip(std::format("打开“{}”", app_.file_system().GetUserDataPath().string()));

      if (ImGui::Button(std::format("{} 信息", icons::kSmartToy))) {
        debug_info_dialog_.NotifyOpen(app_.GetDebugInfoString());
      }

      ImGui::EndTabItem();
    }
    if (ImGui::BeginTabItem("按键绑定")) {
      ImGui::Spacing();
      DrawKeybinds();
      ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem("音效")) {
      ImGui::Spacing();
      DrawSounds();
      ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem("场景设置")) {
      ImGui::Spacing();
      DrawScenarioSettingsConfig();
      ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem("动态变体")) {
      ImGui::Spacing();
      DrawDynamicItemsSettings();
      ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem("备份")) {
      ImGui::Spacing();
      DrawBackupSettings();
      ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem("联系与社区")) {
      ImGui::Spacing();
      DrawContactSettings();
      ImGui::EndTabItem();
    }

    ImGui::EndTabBar();
  }

  std::string FloatsToCommaSeparatedList(const google::protobuf::RepeatedField<float>& list) {
    return absl::StrJoin(list, ", ", [](std::string* out, float val) {
      absl::StrAppendFormat(out, "%s", MaybeIntToString(val, 1));
    });
  }

  std::vector<float> ParseCommaSeparatedFloats(absl::string_view input) {
    std::vector<float> numbers;

    for (absl::string_view token : absl::StrSplit(input, ',', absl::SkipEmpty())) {
      float val;
      if (absl::SimpleAtof(absl::StripAsciiWhitespace(token), &val)) {
        numbers.push_back(val);
      }
    }

    return numbers;
  }

  void DrawDynamicItemsSettings() {
    ImGui::IdGuard cid("DynamicItemsSettings");

    // Dynamic cm360s settings

    ImGui::AlignTextToFramePadding();
    ImGui::TextWrapped(
        "指定自动生成的灵敏度训练列表和指南中"
        "可用的 cm/360 变体。");

    ImGui::Indent();
    Settings& s = updater_.settings;
    bool was_override = has_cm360_override_;
    ImGui::InputBool("自定义默认值", CreateBoolField(&has_cm360_override_));
    if (has_cm360_override_) {
      if (!was_override && cm360s_text_.empty()) {
        if (s.default_cm_per_360s().empty()) {
          for (int cm : kDefaultCm360s) {
            s.add_default_cm_per_360s(cm);
          }
        }
        cm360s_text_ = FloatsToCommaSeparatedList(s.default_cm_per_360s());
      }

      ImGui::InputText("##InputText", &cm360s_text_);

      s.clear_default_cm_per_360s();
      ImGui::Indent();
      for (float val : ParseCommaSeparatedFloats(cm360s_text_)) {
        s.add_default_cm_per_360s(val);
        ImGui::TextFmt("AF 示例场景 {}cm", MaybeIntToString(val, 1));
      }
      ImGui::Unindent();

    } else {
      s.clear_default_cm_per_360s();
      cm360s_text_ = "";
    }
    ImGui::Unindent();
  }

  void DrawBackupSettings() {
    ImGui::IdGuard cid("BackupSettings");
    BackupSettings& s = *updater_.settings.mutable_db_backups();

    ImGui::InputBool("启用数据库备份",
                     InvertBoolField(PROTO_BOOL_FIELD(BackupSettings, &s, disable_backups)));

    if (!s.disable_backups()) {
      ImGui::Indent();
      ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("备份间隔（天）")
                          .set_step(1, 1)
                          .set_min(1)
                          .set_default(1)
                          .set_width(char_x_ * 10),
                      PROTO_INT_FIELD(BackupSettings, &s, backup_every_n_days));
      ImGui::SameLine();
      ImGui::HelpMarker("1 表示每天备份，2 表示每两天备份一次。");

      ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("最多保留的备份数")
                          .set_step(1, 1)
                          .set_min(1)
                          .set_default(12)
                          .set_width(char_x_ * 10),
                      PROTO_INT_FIELD(BackupSettings, &s, max_backups_to_keep));

      ImGui::Unindent();
    }

    ImGui::SpacedSeparator();

    auto folder = app_.file_system().GetUserDataPath("db/backups");
    if (ImGui::Button(std::format("{} 备份文件夹", icons::kOpenInNew))) {
      OpenFolderInExplorer(folder);
    }
    ImGui::HelpTooltip(std::format("打开“{}”", folder.string()));
  }

  void DrawContactSettings() {
    ImGui::IdGuard cid("ContactSettings");

    std::vector<std::pair<std::string, std::string>> items{
        {"Github", "https://github.com/mjohns/FpsAimForge"},
        {"Reddit", "https://www.reddit.com/r/FpsAimForge/"},
        {"Youtube", "https://www.youtube.com/@FpsAimForge"},
        {"Discord", "https://discord.gg/jQ2XCRK8YB"},
    };

    if (ImGui::BeginTable("ContactTable", 2)) {
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, char_x_ * 8);
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

      ImGui::LoopId loop_id;
      for (auto& entry : items) {
        auto lid = loop_id.Get();
        ImGui::TableNextRow();

        ImGui::TableNextColumn();
        std::string url = entry.second;
        if (ImGui::Button(entry.first)) {
          OpenUrlInBrowser(url);
        }
        ImGui::HelpTooltip("在浏览器中打开链接。部分系统可能不会自动切换到浏览器。",
                           0.4);

        ImGui::TableNextColumn();
        ImGui::InputText("##UrlInput", &url, ImGuiInputTextFlags_ReadOnly);
        ;
      }

      ImGui::EndTable();
    }
  }

  void DrawKeybinds() {
    if (ImGui::BeginTable("KeybindsColumns", 2)) {
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, char_x_ * 20);
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

      ImGui::LoopId loop_id;
      for (KeybindItem& item : keybind_items_) {
        auto lid = loop_id.Get("KeyMapItem");

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::AlignTextToFramePadding();
        ImGui::Text(item.label);

        if (item.help_text.size() > 0) {
          ImGui::SameLine();
          ImGui::HelpMarker(item.help_text);
        }

        ImGui::TableNextColumn();
        float entry_width = char_x_ * 10;
        ImGui::SameLine();
        KeyMappingEntry(&item, 1, entry_width);
        ImGui::SameLine();
        ImGui::Text("  ");
        ImGui::SameLine();
        KeyMappingEntry(&item, 2, entry_width);
        ImGui::SameLine();
        ImGui::Text("  ");
        ImGui::SameLine();
        KeyMappingEntry(&item, 3, entry_width);
        ImGui::SameLine();
        ImGui::Text("  ");
        ImGui::SameLine();
        KeyMappingEntry(&item, 4, entry_width);
      }
      ImGui::EndTable();
    }
  }

  void DrawScenarioSettingsConfig() {
    ImGui::InputBool("按场景保存设置",
                     InvertBoolField(PROTO_BOOL_FIELD(
                         Settings, &updater_.settings, disable_per_scenario_settings)));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "关闭后将忽略下方设置，"
        "所有场景共用同一套设置。");
    ImGui::SpacedSeparator();

    ScenarioSettingsConfig& config = *updater_.settings.mutable_scenario_settings_config();

    float char_x = ImGui::GetDefaultCharSizeX();
    auto draw_item = [&](const std::string& name,
                         Field<ScenarioSettingsStoreType> type_field,
                         bool default_global = false) {
      ImGui::IdGuard cid(name);
      ImGui::AlignTextToFramePadding();
      ImGui::Text(name);
      ImGui::SameLine();
      auto type = type_field.get();
      if (!type_field.has()) {
        type = default_global ? ScenarioSettingsStoreType::STORE_GLOBALLY
                              : ScenarioSettingsStoreType::STORE_PER_SCENARIO;
      }
      ImGui::SimpleTypeDropdown("##TypeSelector", &type, kScenarioSettingsStoreTypes, char_x * 12);
      type_field.set(type);
    };

    ImGui::Text("选择需要按场景单独保存的设置");
    ImGui::SameLine();
    ImGui::HelpMarker(
        "选择“场景”可为每个场景单独保存此项；选择“全局”则"
        "所有场景共用同一个值。");

    ImGui::Indent();
    draw_item("cm/360",
              PROTO_FIELD(ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, cm_per_360));
    draw_item("主题",
              PROTO_FIELD(ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, theme_name));
    draw_item(
        "准星",
        PROTO_FIELD(ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, crosshair_name));
    draw_item(
        "准星大小",
        PROTO_FIELD(ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, crosshair_size));
    draw_item(
        "跟枪时自动按住开火键",
        PROTO_FIELD(ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, auto_hold_tracking),
        /*default_global=*/true);
    draw_item("血条",
              PROTO_FIELD(ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, health_bar),
              /*default_global=*/true);
    draw_item(
        "启用节拍器",
        PROTO_FIELD(ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, enable_metronome));
    draw_item(
        "节拍器速度（BPM）",
        PROTO_FIELD(ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, metronome_bpm));
    draw_item(
        "跟枪每秒判定次数",
        PROTO_FIELD(
            ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, tracking_shots_per_second),
        /*default_global=*/true);
    draw_item("移动",
              PROTO_FIELD(ScenarioSettingsStoreType, ScenarioSettingsConfig, &config, movement),
              /*default_global=*/true);
    ImGui::Unindent();
  }

  void DrawSounds() {
    SoundSettings& s = *updater_.settings.mutable_sounds();

    sound_input_dialog_.Draw(app_);

    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("跟枪每秒判定次数")
                          .set_step(0.5, 5)
                          .set_width(char_x_ * 9)
                          .set_is_optional()
                          .set_min(0.1)
                          .set_default(9),
                      PROTO_FLOAT_FIELD(Settings, &updater_.settings, tracking_shots_per_second));

    bool has_proximity_sounds = updater_.settings.has_proximity_max_shots_per_second() ||
                                updater_.settings.has_proximity_min_shots_per_second();
    ImGui::InputBool("中心跟踪每秒判定次数", CreateBoolField(&has_proximity_sounds));

    if (has_proximity_sounds) {
      ImGui::Indent();
      ImGui::InputFloat(
          ImGui::InputFloatParams::WithLabelAsId("慢速")
              .set_step(0.5, 5)
              .set_width(char_x_ * 9)
              .set_min(0.1)
              .set_default(4),
          PROTO_FLOAT_FIELD(Settings, &updater_.settings, proximity_min_shots_per_second));
      ImGui::InputFloat(
          ImGui::InputFloatParams::WithLabelAsId("快速")
              .set_step(0.5, 5)
              .set_width(char_x_ * 9)
              .set_min(0.1)
              .set_default(10),
          PROTO_FLOAT_FIELD(Settings, &updater_.settings, proximity_max_shots_per_second));
      ImGui::Unindent();
    } else {
      updater_.settings.clear_proximity_min_shots_per_second();
      updater_.settings.clear_proximity_max_shots_per_second();
    }

    ImGui::SpacedSeparator();

    {
      ImGui::AlignTextToFramePadding();
      ImGui::Text("音量");
      ImGui::SameLine();
      float volume_level = 1;
      if (s.has_master_volume_level()) {
        volume_level = s.master_volume_level();
      }
      ImGui::SetNextItemWidth(35 * char_x_);
      ImGui::SliderFloat("##VolumeLevel", &volume_level, 0, 2, "%.2f");
      s.set_master_volume_level(volume_level);
    }

    ImGui::SpacedSeparator();

    if (ImGui::BeginTable("SoundsColumns", 4, ImGui::kDefaultTableFlags)) {
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, char_x_ * 16);
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);

      auto sound_input = [this](
                             const std::string& label, const std::string& help, SoundItem* item) {
        ImGui::IdGuard cid(label);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();

        ImGui::AlignTextToFramePadding();
        ImGui::Text(label);
        if (!help.empty()) {
          ImGui::SameLine();
          ImGui::HelpMarker(help);
        }

        std::string* sound_name = item->mutable_name();

        ImGui::TableNextColumn();
        if (ImGui::Button(icons::kPlayArrow)) {
          app_.sound_manager().LoadAndPlaySound(*item);
        }
        ImGui::SameLine();
        ImGui::SetNextItemWidth(25 * char_x_);
        ImGui::InputText("##SoundNameInput", sound_name);

        ImGui::SameLine();
        if (ImGui::Button(icons::kEdit)) {
          sound_input_dialog_.NotifyOpen(sound_name, app_);
        }

        ImGui::TableNextColumn();
        bool has_volume_level = item->has_volume_level();
        ImGui::InputBool("音量", CreateBoolField(&has_volume_level));
        if (has_volume_level) {
          float volume_level = item->has_volume_level() ? item->volume_level() : 1.0f;
          ImGui::SameLine();
          ImGui::SetNextItemWidth(char_x_ * 16);
          ImGui::SliderFloat("##VolumeLevel", &volume_level, 0, 2, "%.2f");
          item->set_volume_level(volume_level);
        } else {
          item->clear_volume_level();
        }

        ImGui::TableNextColumn();
        ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("音调调整")
                              .set_is_optional()
                              .set_range(0.01, 100)
                              .set_step(0.02, 0.2)
                              .set_width(char_x_ * 12)
                              .set_default(1),
                          PROTO_FLOAT_FIELD(SoundItem, item, pitch_modifier));
      };

      sound_input("点射未命中", "", s.mutable_click_miss());
      sound_input("点射命中", "", s.mutable_click_hit());
      sound_input("点射击破", "", s.mutable_click_kill());

      sound_input("跟枪未命中", "", s.mutable_tracking_miss());
      sound_input("跟枪命中", "", s.mutable_tracking_hit());
      sound_input("跟枪击破", "", s.mutable_tracking_kill());

      sound_input("节拍器", "", s.mutable_metronome());
      sound_input("装填", "", s.mutable_reload());
      sound_input(
          "目标超时",
          "目标因超时而消失时播放的音效，适用于脉冲或反应训练场景。",
          s.mutable_target_expired());

      ImGui::EndTable();
    }

    ImGui::SpacedSeparator();

    auto sounds_folder = app_.file_system().GetUserDataPath("resources/sounds");
    if (ImGui::Button(std::format("{} 音效文件夹", icons::kOpenInNew))) {
      OpenFolderInExplorer(sounds_folder);
    }
    ImGui::HelpTooltip(std::format("打开“{}”", sounds_folder.string()));
  }

  void DrawScreen() override {
    ImGui::IdGuard cid("SettingsScreen");
    char_x_ = ImGui::GetDefaultCharSizeX();

    DrawTopBar();

    if (BeginMainWindow("MainWindow", 0.8)) {
      DrawSettings();
    }
    ImGui::End();
  }

  void DrawControls() {
    {
      ImVec2 sz = ImVec2(char_x_ * 14, 0.0f);
      if (ImGui::Button("保存", sz)) {
        app_.settings_manager().MarkDirty();
        updater_.SaveIfChangesMade(scenario_id_);
        PopSelf();
      }
    }
    {
      ImGui::SameLine();
      ImVec2 sz = ImVec2(0, 0.0f);
      if (ImGui::Button("取消", sz)) {
        PopSelf();
      }
    }
  }

  void KeyMappingEntry(KeybindItem* item, int i, float width) {
    ImGui::IdGuard cid(std::format("KeymapEntry{}", i));
    std::string value;
    if (item->is_capturing_index == i) {
      value = "...";
    } else if (i == 1) {
      value = item->mapping->mapping1();
    } else if (i == 2) {
      value = item->mapping->mapping2();
    } else if (i == 3) {
      value = item->mapping->mapping3();
    } else if (i == 4) {
      value = item->mapping->mapping4();
    }

    static const std::unordered_map<std::string, std::string> mouse_button_labels = {
        {"Left Click", "鼠标左键"}, {"Middle Click", "鼠标中键"}, {"Right Click", "鼠标右键"},
        {"Mouse X1", "鼠标侧键 1"}, {"Mouse X2", "鼠标侧键 2"}};
    auto label = mouse_button_labels.find(value);
    if (ImGui::Button(label == mouse_button_labels.end() ? value : label->second, ImVec2(width, 0))) {
      for (KeybindItem& other_item : keybind_items_) {
        other_item.is_capturing_index = 0;
      }

      item->is_capturing_index = i;
      capture_key_fn_ = [item, i](const SDL_Event& event) {
        std::string key_value = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN
                                    ? GetMouseButtonName(event.button.button)
                                    : SDL_GetKeyName(event.key.key);
        if (i == 1) {
          item->mapping->set_mapping1(key_value);
        } else if (i == 2) {
          item->mapping->set_mapping2(key_value);
        } else if (i == 3) {
          item->mapping->set_mapping3(key_value);
        } else if (i == 4) {
          item->mapping->set_mapping4(key_value);
        }
        item->is_capturing_index = 0;
      };
    }
    ImGui::SameLine();
    if (ImGui::ClearButton()) {
      if (i == 1) {
        item->mapping->set_mapping1("");
      } else if (i == 2) {
        item->mapping->set_mapping2("");
      } else if (i == 3) {
        item->mapping->set_mapping3("");
      } else if (i == 4) {
        item->mapping->set_mapping4("");
      }
    }
  }

  void OnEvent(const SDL_Event& event, bool user_is_typing) override {
    bool is_capturable =
        event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (capture_key_fn_ && is_capturable) {
      auto capture = capture_key_fn_;
      capture_key_fn_ = {};
      capture(event);
    }
  }

 private:
  void DrawTopBar() {
    float width = char_x_ * 12.9;
    float middle = app_.screen_info().width / 2.0;
    // ImGui::SetNextWindowBgAlpha();
    ImGui::SetNextWindowPos(ImVec2(middle - width / 2.0, char_x_ / 3.0));
    ImGui::SetNextWindowSize(ImVec2(width, -1));
    ImGui::Begin("TopBar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);

    float start_x = ImGui::GetCursorPosX();

    if (ImGui::Button(std::format("{} 保存", icons::kSave))) {
      app_.settings_manager().MarkDirty();
      updater_.SaveIfChangesMade(scenario_id_);
      PopSelf();
    }
    ImGui::SameLine();
    if (ImGui::Button("取消")) {
      PopSelf();
    }

    ImGui::End();
  }

  bool BeginMainWindow(const std::string& name, float width_multiple) {
    float padding = char_x_ * 0.3;
    float start_y = ImGui::GetCursorPosY() + ImGui::GetTextLineHeight() * 0.9;
    float end_y = app_.screen_info().height - padding;
    float width = app_.screen_info().width * width_multiple;
    float height = end_y - start_y;

    ImGui::SetNextWindowPos(ImVec2((app_.screen_info().width - width) / 2.0, start_y));
    ImGui::SetNextWindowSize(ImVec2(width, height));
    return ImGui::Begin(
        name.c_str(), nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove);
  }

  void Line() {
    ImGui::Spacing();
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::Spacing();
  }

  SettingsUpdater updater_;
  std::vector<std::string> theme_names_;
  std::vector<std::string> crosshair_names_;
  const std::string scenario_id_;

  std::function<void(const SDL_Event&)> capture_key_fn_;
  std::vector<KeybindItem> keybind_items_;
  float char_x_ = 0;

  SoundInputDialog sound_input_dialog_;

  bool read_display_names_ = false;
  std::vector<std::string> display_names_;

  ImGui::MultilineTextEntryDialog debug_info_dialog_{"DebugInfoDialog"};

  bool has_cm360_override_ = false;
  std::string cm360s_text_;
};

}  // namespace

std::unique_ptr<UiScreen> CreateSettingsScreen(const std::string& current_scenario_id) {
  return std::make_unique<SettingsScreen>(current_scenario_id);
}

}  // namespace aim
