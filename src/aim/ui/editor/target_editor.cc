#include "target_editor.h"

#include <functional>
#include <string>

#include "aim/common/field.h"
#include "aim/common/imgui_ext.h"
#include "aim/common/mat_icons.h"
#include "aim/proto/scenario.pb.h"
#include "aim/ui/editor/profile_list_editor.h"
#include "imgui.h"

namespace aim {
namespace {

// Types that don't require speed to be set.
const std::unordered_set<ScenarioDef::TypeCase> kNoSpeedScenarioTypes = {
    ScenarioDef::kStaticDef,
    ScenarioDef::kReferenceDef,
};

// These types don't support acceleration (yet).
const std::unordered_set<ScenarioDef::TypeCase> kAccelerationDisabledScenarioTypes = {
    ScenarioDef::kLinearDef,
    ScenarioDef::kBarrelDef,
    ScenarioDef::kWallWanderDef,
    ScenarioDef::kCircleDef,
    ScenarioDef::kSineDef,
};

void DrawTargetProfile(float char_x, ScenarioDef& def, TargetProfile* profile) {
  ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("半径")
                                .set_step(0.05, 0.5)
                                .set_min(0.01)
                                .set_default(2)
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(TargetProfile, profile, target_radius));

  if (kNoSpeedScenarioTypes.contains(def.type_case())) {
    profile->clear_speed();
    profile->clear_acceleration();
  } else {
    ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("速度")
                                  .set_step(1, 10)
                                  .set_min(0.1)
                                  .set_default(100)
                                  .set_zero_is_unset()
                                  .set_width(char_x * 10),
                              PROTO_JITTERED_FIELD(TargetProfile, profile, speed));

    if (kAccelerationDisabledScenarioTypes.contains(def.type_case())) {
      profile->clear_acceleration();
    } else {
      ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("加速度")
                                    .set_step(5, 50)
                                    .set_min(1)
                                    .set_default(200)
                                    .set_is_optional()
                                    .set_width(char_x * 10),
                                PROTO_JITTERED_FIELD(TargetProfile, profile, acceleration));
    }
  }

  bool use_pill = profile->has_pill();
  ImGui::InputBool("使用胶囊形目标", CreateBoolField(&use_pill));
  ImGui::SameLine();
  ImGui::HelpMarker("将球形目标改为胶囊形。");
  if (use_pill) {
    ImGui::Indent();
    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("高度")
                          .set_default(20)
                          .set_min(0.1)
                          .set_width(char_x * 12)
                          .set_step(0.5, 1),
                      PROTO_FLOAT_FIELD(PillTargetDef, profile->mutable_pill(), height));
    ImGui::Unindent();
  } else {
    profile->clear_pill();
  }

  bool has_growth = profile->target_radius_growth_time_seconds() > 0;
  ImGui::InputBool("脉冲", CreateBoolField(&has_growth));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "目标会在指定时间内逐渐变为设定大小。"
      "届时仍未被击破的目标将被移除。");
  if (has_growth) {
    ImGui::Indent();
    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("时长（秒）")
                          .set_default(2)
                          .set_width(char_x * 10)
                          .set_step(0.1, 0.5)
                          .set_min(0.1),
                      PROTO_FLOAT_FIELD(TargetProfile, profile, target_radius_growth_time_seconds));

    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("最终半径")
                          .set_default(3)
                          .set_width(char_x * 10)
                          .set_step(0.1, 0.5)
                          .set_min(0.01),
                      PROTO_FLOAT_FIELD(TargetProfile, profile, target_radius_growth_size));

    ImGui::InputFloat(
        ImGui::InputFloatParams::WithLabelAsId("最终大小保持时间")
            .set_step(0.1, 0.5)
            .set_min(0)
            .set_default(0)
            .set_is_optional()
            .set_width(char_x * 10),
        PROTO_FLOAT_FIELD(TargetProfile, profile, target_radius_growth_final_size_time_seconds));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "目标达到最终大小后额外保留的时间，不计入脉冲时长。"
        "默认为 0，即达到最终大小后立即移除。");

    ImGui::InputFloat(
        ImGui::InputFloatParams::WithLabelAsId("加速系数")
            .set_step(0.05, 0.1)
            .set_min(0)
            .set_max(1)
            .set_default(0.5)
            .set_is_optional()
            .set_width(char_x * 10),
        PROTO_FLOAT_FIELD(TargetProfile, profile, target_radius_growth_acceleration_factor));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "控制半径变化的加速程度。默认值 0 表示匀速变化。"
        "1 表示最大加速，此时起始变化速度为零，"
        "结束时达到最快。");

    ImGui::InputJitteredFloat(
        ImGui::InputFloatParams::WithLabelAsId("初始延迟（秒）")
            .set_is_optional()
            .set_step(0.1, 0.5)
            .set_min(0.01)
            .set_default(0.5)
            .set_width(char_x * 10),
        PROTO_JITTERED_FIELD(TargetProfile, profile, target_radius_growth_initial_delay_seconds));
    ImGui::SameLine();
    ImGui::HelpMarker("目标保持初始半径的时间，之后开始改变大小。");
    ImGui::Unindent();
  } else {
    profile->clear_target_radius_growth_time_seconds();
    profile->clear_target_radius_growth_final_size_time_seconds();
    profile->clear_target_radius_growth_size();
    profile->clear_target_radius_growth_acceleration_factor();
    profile->clear_target_radius_growth_initial_delay_seconds();
    profile->clear_target_radius_growth_initial_delay_seconds_jitter();
  }

  if (def.shot_type().type_case() == ShotType::kClickMulti ||
      def.shot_type().type_case() == ShotType::kTrackingKill) {
    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("击破时的目标半径")
                          .set_step(0.1, 0.5)
                          .set_min(0.1)
                          .set_default(profile->target_radius())
                          .set_is_optional()
                          .set_width(char_x * 10),
                      PROTO_FLOAT_FIELD(TargetProfile, profile, target_radius_at_kill));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "随着剩余生命减少，"
        "目标半径会逐渐变为此值。");
  } else {
    profile->clear_target_radius_at_kill();
  }
}

}  // namespace

void DrawTargetEditor(ScenarioDef& def) {
  ImGui::IdGuard cid("TargetEditor");
  TargetDef* t = def.mutable_target_def();

  float char_x = ImGui::GetDefaultCharSizeX();

  ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("目标数量")
                      .set_step(1, 1)
                      .set_min(1)
                      .set_default(1)
                      .set_width(char_x * 8),
                  PROTO_INT_FIELD(TargetDef, t, num_targets));

  if (t->profiles_size() == 0) {
    t->add_profiles();
  }

  ImGui::SpacedSeparator();

  ImGui::Text("目标配置");
  ImGui::Indent();
  DrawProfileList("ProfileList",
                  "配置",
                  PROTO_PTR_FIELD(ProfileListInfo, TargetDef, t, profiles_info),
                  t->mutable_profiles(),
                  std::bind_front(&DrawTargetProfile, char_x, def));
  ImGui::Unindent();

  ImGui::SpacedSeparator();

  ImGui::InputBool("最新生成的目标虚化",
                   PROTO_BOOL_FIELD(TargetDef, t, newest_target_is_ghost));
  ImGui::SameLine();
  ImGui::HelpMarker("虚化的目标以另一种颜色显示，无法击破。");

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("靠墙虚化")
                        .set_is_optional()
                        .set_default(15)
                        .set_min(1)
                        .set_step(1, 5)
                        .set_width(char_x * 10),
                    PROTO_PERCENT_FIELD(TargetDef, t, ghost_border_percent));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "当目标与墙面的距离低于指定比例时，"
      "目标将虚化。");

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("新目标生成延迟")
                        .set_is_optional()
                        .set_zero_is_unset()
                        .set_step(0.05, 0.25)
                        .set_min(0.01)
                        .set_default(0.2)
                        .set_width(char_x * 10),
                    PROTO_FLOAT_FIELD(TargetDef, t, new_target_delay_seconds));

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("自动移除时间")
                        .set_is_optional()
                        .set_zero_is_unset()
                        .set_step(0.05, 0.25)
                        .set_min(0.01)
                        .set_default(0.2)
                        .set_width(char_x * 10),
                    PROTO_FLOAT_FIELD(TargetDef, t, remove_target_after_seconds));

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("初始生成间隔")
                        .set_is_optional()
                        .set_zero_is_unset()
                        .set_step(0.05, 0.25)
                        .set_min(0.01)
                        .set_default(0.2)
                        .set_width(char_x * 10),
                    PROTO_FLOAT_FIELD(TargetDef, t, stagger_initial_targets_seconds));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "场景开始时，相邻两次生成目标的间隔（秒）。");

  bool has_delayed_targets = t->delayed_target_times_size() > 0;
  ImGui::InputBool("延迟生成的目标", CreateBoolField(&has_delayed_targets));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "这些目标在指定延迟后首次出现。例如，目标数为 3，"
      "列表中有两个延迟值，则第一个目标立即生成，"
      "另外两个分别在对应的延迟时间后生成。");
  if (has_delayed_targets) {
    if (t->delayed_target_times_size() == 0) {
      t->add_delayed_target_times(1);
    }
    int delete_i = -1;
    bool add_item = false;
    ImGui::LoopId loop_id;
    ImGui::Indent();
    for (int i = 0; i < t->delayed_target_times_size(); ++i) {
      auto lid = loop_id.Get("DelayedTargetItem");
      float& value = (*t->mutable_delayed_target_times())[i];

      ImGui::InputFloat(
          ImGui::InputFloatParams("数值").set_min(0.01).set_step(0.1, 2).set_width(char_x * 10),
          CreateFloatField(&value));
      ImGui::SameLine();
      if (ImGui::ClearButton()) {
        delete_i = i;
      }
    }
    if (ImGui::Button("添加")) {
      add_item = true;
    }
    ImGui::Unindent();

    if (delete_i >= 0) {
      t->mutable_delayed_target_times()->erase(t->mutable_delayed_target_times()->begin() +
                                               delete_i);
    }

    if (add_item) {
      t->mutable_delayed_target_times()->Add(1);
    }
  } else {
    t->clear_delayed_target_times();
  }
  ImGui::SpacedSeparator();
}

}  // namespace aim
