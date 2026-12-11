#include "scenario_type_editor.h"

#include <format>
#include <functional>
#include <optional>

#include "aim/common/field.h"
#include "aim/common/imgui_ext.h"
#include "aim/common/mat_icons.h"
#include "aim/core/application.h"
#include "aim/core/scenario_manager.h"
#include "aim/scenario/scenario_overrides.h"
#include "aim/ui/editor/profile_list_editor.h"
#include "aim/ui/editor/room_editor.h"
#include "aim/ui/editor/scenario_editor_common.h"
#include "aim/ui/editor/scenario_editor_screen.h"
#include "aim/ui/editor/strafe_editor.h"
#include "aim/ui/search_selector.h"
#include "imgui/misc/cpp/imgui_stdlib.h"

namespace aim {
namespace {

void DrawWallArcEditor(WallArcScenarioDef& d) {
  ImGui::IdGuard cid("WallArcEditor");

  ImGui::AlignTextToFramePadding();
  ImGui::Text("宽度");
  ImGui::SameLine();
  DrawRegionLengthEditor("宽度", RegionLength::kXPercentValue, d.mutable_width(), 50);
  ImGui::SameLine();
  ImGui::HelpMarker("将弧线拉伸至指定宽度");

  ImGui::AlignTextToFramePadding();
  ImGui::Text("高度");
  ImGui::SameLine();
  DrawRegionLengthEditor("高度", RegionLength::kYPercentValue, d.mutable_height(), 50);

  ImGui::AlignTextToFramePadding();
  ImGui::Text("高度范围");
  ImGui::SameLine();
  DrawOptionalRegionLengthEditor(
      "高度范围",
      RegionLength::kYPercentValue,
      PROTO_PTR_FIELD(RegionLength, WallArcScenarioDef, &d, height_jitter),
      0);

  ImGui::InputBool("上下翻转", PROTO_BOOL_FIELD(WallArcScenarioDef, &d, reflect));
  ImGui::SameLine();
  ImGui::HelpMarker("将弧线上下翻转。");

  ImGui::InputBool("从地面开始", PROTO_BOOL_FIELD(WallArcScenarioDef, &d, start_on_ground));
}

void DrawSineEditor(SineScenarioDef& d) {
  ImGui::IdGuard cid("SineEditor");

  ImGui::AlignTextToFramePadding();
  ImGui::Text("高度");
  ImGui::SameLine();
  DrawRegionLengthEditor("高度", RegionLength::kYPercentValue, d.mutable_height(), 20);

  ImGui::AlignTextToFramePadding();
  ImGui::Text("宽度");
  ImGui::SameLine();
  DrawRegionLengthEditor("宽度", RegionLength::kXPercentValue, d.mutable_width(), 20);

  ImGui::InputBool("初始向左", PROTO_BOOL_FIELD(SineScenarioDef, &d, going_left));
}

void DrawCircleEditor(CircleScenarioDef& d) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid("CircleEditor");

  ImGui::AlignTextToFramePadding();
  ImGui::Text("半径");
  ImGui::SameLine();
  DrawRegionLengthEditor("半径", RegionLength::kXPercentValue, d.mutable_radius(), 30);

  ImGui::AlignTextToFramePadding();
  ImGui::Text("最终半径");
  ImGui::SameLine();
  DrawOptionalRegionLengthEditor("FinalRadius",
                                 RegionLength::kXPercentValue,
                                 PROTO_PTR_FIELD(RegionLength, CircleScenarioDef, &d, final_radius),
                                 10);
  ImGui::SameLine();
  ImGui::HelpMarker(
      "半径会在场景运行期间逐渐变为此值"
      "（或在改变方向时达到此值）。");

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("起始角度")
                        .set_step(5, 30)
                        .set_width(char_x * 10),
                    PROTO_FLOAT_FIELD(CircleScenarioDef, &d, start_degrees));
  ImGui::SameLine();
  ImGui::HelpMarker("0 度从钟面 3 点位置开始，沿逆时针方向旋转。");

  ImGui::InputBool("初始顺时针", PROTO_BOOL_FIELD(CircleScenarioDef, &d, rotate_clockwise));

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("换向间隔")
                        .set_is_optional()
                        .set_step(1, 5)
                        .set_min(5)
                        .set_default(30)
                        .set_width(char_x * 10),
                    PROTO_FLOAT_FIELD(CircleScenarioDef, &d, switch_after_seconds));

  ImGui::SpacedSeparator();

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("纵向拉伸")
                        .set_step(0.05, 0.1)
                        .set_default(0.8)
                        .set_min(0.1)
                        .set_is_optional()
                        .set_width(char_x * 10),
                    PROTO_FLOAT_FIELD(CircleScenarioDef, &d, stretch_y));
  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("横向拉伸")
                        .set_step(0.05, 0.1)
                        .set_default(0.8)
                        .set_min(0.1)
                        .set_is_optional()
                        .set_width(char_x * 10),
                    PROTO_FLOAT_FIELD(CircleScenarioDef, &d, stretch_x));

  ImGui::SpacedSeparator();

  ImGui::AlignTextToFramePadding();
  ImGui::Text("深度");
  ImGui::SameLine();
  DrawRegionLengthEditor("深度", RegionLength::kDepthPercentValue, d.mutable_depth(), 0);
  ImGui::SameLine();
  ImGui::HelpMarker("距墙距离");
}

void DrawWallWanderProfile(float char_x, WallWanderProfile* p) {
  ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("转向间隔")
                                .set_step(0.1, 2)
                                .set_min(0.1)
                                .set_default(2)
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(WallWanderProfile, p, turn_time));
  ImGui::SameLine();
  ImGui::HelpMarker("切换方向前，持续向同一方向转动的时间。");

  ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("转向速率")
                                .set_step(10, 30)
                                .set_default(300)
                                .set_min(0)
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(WallWanderProfile, p, turn_rate));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "每秒转过的角度。两次转向之间，"
      "转速会根据转向时间平滑变化。");
}

void DrawWallWanderEditor(WallWanderScenarioDef& d) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid("WallWanderEditor");

  if (d.profiles_size() == 0) {
    d.add_profiles();
  }
  ImGui::Text("游走配置");
  ImGui::Indent();
  DrawProfileList("WanderProfileList",
                  "配置",
                  PROTO_PTR_FIELD(ProfileListInfo, WallWanderScenarioDef, &d, profiles_info),
                  d.mutable_profiles(),
                  std::bind_front(&DrawWallWanderProfile, char_x));
  ImGui::Unindent();
}

void DrawLinearEditor(LinearScenarioDef& d) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid("LinearEditor");

  ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("角度")
                                .set_step(1, 3)
                                .set_min(0)
                                .set_max(90)
                                .set_default(0)
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(LinearScenarioDef, &d, angle));

  ImGui::AlignTextToFramePadding();
  ImGui::Text("初始水平方向");
  ImGui::SameLine();
  Direction left_right_direction_type = d.has_left_right_initial_direction()
                                            ? d.left_right_initial_direction()
                                            : Direction::DIRECTION_IN;
  ImGui::SimpleTypeDropdown("LeftRightDirectionTypeDropdown",
                            &left_right_direction_type,
                            kLeftRightDirections,
                            char_x * 20);
  d.set_left_right_initial_direction(left_right_direction_type);

  ImGui::AlignTextToFramePadding();
  ImGui::Text("初始垂直方向");
  ImGui::SameLine();
  Direction up_down_direction_type = d.up_down_initial_direction();
  ImGui::SimpleTypeDropdown(
      "UpDownDirectionTypeDropdown", &up_down_direction_type, kUpDownDirections, char_x * 20);
  d.set_up_down_initial_direction(up_down_direction_type);
}

void DrawBarrelEditor(ScenarioDef& def) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid("BarrelEditor");
  BarrelScenarioDef& d = *def.mutable_barrel_def();

  if (!def.room().has_barrel_room()) {
    ImGui::Text("需要使用桶形房间");
    return;
  }

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("反弹朝向的中心区域比例")
                        .set_step(1, 5)
                        .set_min(1)
                        .set_default(40)
                        .set_width(char_x * 10),
                    PROTO_PERCENT_FIELD(BarrelScenarioDef, &d, direction_radius_percent));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "目标撞墙后，会朝中心区域内的随机位置反弹。"
      "区域半径越小，反弹方向越接近圆心。");

  if (!d.has_target_placement_strategy()) {
    d.mutable_target_placement_strategy()->mutable_min_distance()->set_value(15);
    CircleTargetRegion* region =
        d.mutable_target_placement_strategy()->add_regions()->mutable_circle();
    region->mutable_diameter()->set_x_percent_value(0.92);
    region->mutable_inner_diameter()->set_x_percent_value(0.6);
  }
}

void DrawBounceProfile(float char_x, BounceProfile* p) {
  ImGui::AlignTextToFramePadding();
  ImGui::Text("弹跳高度");
  ImGui::SameLine();
  DrawJitteredRegionLengthEditor("BounceHeight",
                                 RegionLength::kYPercentValue,
                                 p->mutable_height(),
                                 p->mutable_height_jitter(),
                                 30);

  ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("弹跳延迟")
                                .set_step(0.01, 0.05)
                                .set_zero_is_unset()
                                .set_min(0)
                                .set_default(0)
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(BounceProfile, p, delay_seconds));
  ImGui::InputBool("仅在地面延迟", PROTO_BOOL_FIELD(BounceProfile, p, only_delay_on_floor));

  ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("滞空时间")
                                .set_step(0.01, 0.05)
                                .set_zero_is_unset()
                                .set_min(0)
                                .set_default(0)
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(BounceProfile, p, float_time));

  ImGui::InputJitteredFloat(
      GetDefaultMultiplierInputParams("速度倍率").set_is_optional().set_width(char_x * 10),
      PROTO_JITTERED_FIELD(BounceProfile, p, speed_multiplier));

  ImGui::InputJitteredFloat(GetDefaultMultiplierInputParams("加速度倍率")
                                .set_is_optional()
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(BounceProfile, p, acceleration_multiplier));

  ImGui::InputJitteredFloat(GetDefaultMultiplierInputParams("下落速度倍率")
                                .set_is_optional()
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(BounceProfile, p, down_speed_multiplier));

  ImGui::InputJitteredFloat(GetDefaultMultiplierInputParams("下落加速度倍率")
                                .set_is_optional()
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(BounceProfile, p, down_acceleration_multiplier));
}

void DrawBounceEditor(BounceScenarioDef& d) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid("BounceEditor");

  ImGui::AlignTextToFramePadding();
  ImGui::Text("地面高度");
  ImGui::SameLine();
  DrawOptionalRegionLengthEditor("FloorHeight",
                                 RegionLength::kYPercentValue,
                                 PROTO_PTR_FIELD(RegionLength, BounceScenarioDef, &d, floor_height),
                                 0);
  ImGui::InputBool("从地面开始", PROTO_BOOL_FIELD(BounceScenarioDef, &d, start_on_floor));

  ImGui::SpacedSeparator();

  if (d.bounce_profiles_size() == 0) {
    d.add_bounce_profiles();
  }
  ImGui::Text("弹跳配置");
  ImGui::Indent();
  DrawProfileList("BounceProfileList",
                  "配置",
                  PROTO_PTR_FIELD(ProfileListInfo, BounceScenarioDef, &d, bounce_profiles_info),
                  d.mutable_bounce_profiles(),
                  std::bind_front(&DrawBounceProfile, char_x));
  ImGui::Unindent();
}

void DrawAngleStrafeProfile(float char_x, AngleStrafeProfile* p) {
  ImGui::AlignTextToFramePadding();
  ImGui::Text("距离");
  ImGui::SameLine();
  DrawJitteredRegionLengthEditor("距离",
                                 RegionLength::kXPercentValue,
                                 p->mutable_distance(),
                                 p->mutable_distance_jitter(),
                                 30);

  ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("角度")
                                .set_step(1, 3)
                                .set_min(0)
                                .set_max(60)
                                .set_default(0)
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(AngleStrafeProfile, p, angle));

  if (p->angle() > 0 || p->angle_jitter() > 0) {
    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("换向概率")
                          .set_step(1, 5)
                          .set_range(0, 100)
                          .set_default(50)
                          .set_width(char_x * 12),
                      PROTO_PERCENT_FIELD(AngleStrafeProfile, p, direction_change_percent));
  } else {
    p->clear_direction_change_percent();
  }

  ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("速度倍率")
                                .set_is_optional()
                                .set_step(0.05, 0.2)
                                .set_min(0)
                                .set_default(1)
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(AngleStrafeProfile, p, speed_multiplier));
  ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("加速度倍率")
                                .set_is_optional()
                                .set_step(0.05, 0.2)
                                .set_min(0)
                                .set_default(1)
                                .set_width(char_x * 10),
                            PROTO_JITTERED_FIELD(AngleStrafeProfile, p, acceleration_multiplier));

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("向中心偏移")
                        .set_is_optional()
                        .set_step(0.1, 0.5)
                        .set_min(0.1)
                        .set_default(0.1)
                        .set_width(char_x * 10),
                    PROTO_FLOAT_FIELD(AngleStrafeProfile, p, center_bias));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "靠近边缘时，通过缩短或延长下一次移动来引导目标向中心靠拢。"
      "0.10 表示将移动距离延长 10%。");
}

void DrawAngleStrafeEditor(AngleStrafeScenarioDef& w) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid("AngleStrafeEditor");
  DrawBoundsEditor("##Bounds", w.mutable_bounds());

  if (w.profiles_size() == 0) {
    w.add_profiles();
  }

  ImGui::SpacedSeparator();

  ImGui::Text("变向配置");
  ImGui::Indent();
  DrawProfileList("StrafeProfileList",
                  "配置",
                  PROTO_PTR_FIELD(ProfileListInfo, AngleStrafeScenarioDef, &w, profiles_info),
                  w.mutable_profiles(),
                  std::bind_front(&DrawAngleStrafeProfile, char_x));
  ImGui::Unindent();

  ImGui::Spacing();

  ImGui::SpacedSeparator();
}

void DrawCenteringEditor(CenteringScenarioDef& c) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid("CenteringEditor");

  const char* kPoints = "路径点";
  const char* kAngle = "角度";

  std::string type = kPoints;
  if (c.has_angle()) {
    type = kAngle;
  }

  ImGui::AlignTextToFramePadding();
  ImGui::Text("类型");
  ImGui::SameLine();
  ImGui::SimpleDropdown("##TypeDrop", &type, {kPoints, kAngle}, char_x * 13);

  bool use_angle = type == kAngle;

  if (use_angle) {
    c.clear_wall_points();
  } else {
    c.clear_angle();
    c.clear_angle_length();
  }

  if (use_angle) {
    ImGui::Indent();
    ImGui::InputJitteredFloat(ImGui::InputFloatParams::WithLabelAsId("角度（度）")
                                  .set_step(1, 5)
                                  .set_width(char_x * 12),
                              PROTO_JITTERED_FIELD(CenteringScenarioDef, &c, angle));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "只指定移动方向和距离。通常用于"
        "桶形房间。");
    DrawRegionLengthEditor("长度", RegionLength::kXPercentValue, c.mutable_angle_length(), 50);
    ImGui::Unindent();
  } else {
    // Ensure two wall points.
    while (c.wall_points_size() < 2) {
      c.add_wall_points();
    }

    ImGui::AlignTextToFramePadding();
    ImGui::Text("点 1");
    ImGui::Indent();
    DrawRegionVec2Editor("Point1", c.mutable_wall_points(0));
    ImGui::Unindent();

    ImGui::AlignTextToFramePadding();
    ImGui::Text("点 2");
    ImGui::Indent();
    DrawRegionVec2Editor("Point2", c.mutable_wall_points(1));
    ImGui::Unindent();

    int remove_at_i = -1;
    for (int i = 2; i < c.wall_points_size(); ++i) {
      ImGui::IdGuard lid("ExtraPoint", i);
      ImGui::AlignTextToFramePadding();
      ImGui::TextFmt("点 {}", i + 1);
      ImGui::SameLine();
      if (ImGui::Button(icons::kCancel)) {
        remove_at_i = i;
      }
      ImGui::Indent();
      DrawRegionVec2Editor("##PointEditor", c.mutable_wall_points(i));
      ImGui::Unindent();
    }

    ImGui::Spacing();
    if (ImGui::Button("添加点")) {
      c.add_wall_points();
    }

    if (remove_at_i > 0) {
      c.mutable_wall_points()->erase(c.mutable_wall_points()->begin() + remove_at_i);
    }
  }
}

}  // namespace

void DrawShotTypeEditor(ShotType& s) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid("ShotTypeEditor");

  if (s.type_case() == ShotType::TYPE_NOT_SET) {
    s.set_click_single(true);
  }
  ShotType::TypeCase type = s.type_case();

  if (ImGui::SimpleTypeDropdown("ShotTypeDropdown", &type, kShotTypes, char_x * 15)) {
    s.Clear();
    if (type == ShotType::kClickSingle) {
      s.set_click_single(true);
    }
    if (type == ShotType::kClickMulti) {
      s.set_click_multi(true);
      s.set_health_clicks(3);
    }
    if (type == ShotType::kTrackingInvincible) {
      s.set_tracking_invincible(true);
    }
    if (type == ShotType::kTrackingProximity) {
      s.set_tracking_proximity(true);
    }
    if (type == ShotType::kTrackingKill) {
      s.set_tracking_kill(true);
      s.set_health_seconds(0.4);
    }
    if (type == ShotType::kPoke) {
      s.set_poke(true);
    }
    if (type == ShotType::kPokeInstant) {
      s.set_poke_instant(true);
    }
  }

  if (type == ShotType::kPoke) {
    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("瞄准击破所需时间")
                          .set_step(0.01, 0.1)
                          .set_min(0.01)
                          .set_default(0.1)
                          .set_is_optional()
                          .set_width(char_x * 10),
                      PROTO_FLOAT_FIELD(ShotType, &s, poke_kill_time_seconds));
  }

  if (type == ShotType::kClickMulti) {
    ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("击破所需点击次数")
                        .set_step(1, 2)
                        .set_min(2)
                        .set_default(3)
                        .set_width(char_x * 10),
                    PROTO_INT_FIELD(ShotType, &s, health_clicks));
  }

  if (type == ShotType::kClickMulti || type == ShotType::kClickSingle) {
    ImGui::InputBool("未命中时移除", PROTO_BOOL_FIELD(ShotType, &s, remove_closest_on_miss));
    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("未命中时虚化")
                          .set_is_optional()
                          .set_step(0.05, 0.2)
                          .set_min(0.05)
                          .set_default(1)
                          .set_width(char_x * 10),
                      PROTO_FLOAT_FIELD(ShotType, &s, ghost_closest_on_miss));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "未命中时，最近的目标会虚化，并在指定时间后移除。");
    if (s.has_ghost_closest_on_miss()) {
      ImGui::Indent();
      ImGui::InputBool("到时恢复为实体",
                       PROTO_BOOL_FIELD(ShotType, &s, unghost_miss_on_expiration));
      ImGui::SameLine();
      ImGui::HelpMarker(
          "时间到后，目标恢复为可点击状态并留在场上。");
      ImGui::Unindent();
    } else {
      s.clear_unghost_miss_on_expiration();
    }

    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("射击间隔")
                          .set_is_optional()
                          .set_step(0.05, 0.2)
                          .set_min(0.05)
                          .set_default(0.5)
                          .set_width(char_x * 10),
                      PROTO_FLOAT_FIELD(ShotType, &s, click_rate_seconds));
    ImGui::SameLine();
    ImGui::HelpMarker("开火后到下一次可开火的间隔（秒）");

    bool has_reload = s.has_reload();
    ImGui::InputBool("装填", CreateBoolField(&has_reload));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "未命中不会扣除准确率分数，但连续未命中"
        "过多时需要重新装填。");
    if (has_reload) {
      s.set_accuracy_penalty(AccuracyPenalty::ACCURACY_PENALTY_NONE);
      ImGui::Indent();
      ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("最大弹量")
                          .set_step(1, 1)
                          .set_default(3)
                          .set_min(1)
                          .set_width(char_x * 10),
                      PROTO_INT_FIELD(ReloadInfo, s.mutable_reload(), max_shots));
      ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("命中时补充弹量")
                          .set_step(1, 1)
                          .set_default(3)
                          .set_min(1)
                          .set_width(char_x * 10),
                      PROTO_INT_FIELD(ReloadInfo, s.mutable_reload(), num_to_reload_on_hit));
      ImGui::SameLine();
      ImGui::HelpMarker("每次命中补充的弹量，总量不超过最大弹量。");

      ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("装填时间")
                            .set_step(0.05, 0.2)
                            .set_min(0.01)
                            .set_default(0.5)
                            .set_width(char_x * 10),
                        PROTO_FLOAT_FIELD(ReloadInfo, s.mutable_reload(), reload_time));
      ImGui::Unindent();

    } else {
      s.clear_reload();
      s.set_accuracy_penalty(AccuracyPenalty::ACCURACY_PENALTY_SQRT);
    }
  } else {
    // Not clicking.
    s.clear_click_rate_seconds();
    s.clear_remove_closest_on_miss();
    s.clear_reload();
    s.clear_accuracy_penalty();
  }

  if (type == ShotType::kTrackingKill) {
    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("击破所需时间")
                          .set_step(0.01, 0.1)
                          .set_min(0.01)
                          .set_default(0.4)
                          .set_width(char_x * 10),
                      PROTO_FLOAT_FIELD(ShotType, &s, health_seconds));
    ImGui::SameLine();
    ImGui::HelpMarker("击破目标所需的时间（秒）。");

    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("生命恢复速率")
                          .set_step(0.1, 0.5)
                          .set_min(0.1)
                          .set_default(1)
                          .set_is_optional()
                          .set_width(char_x * 10),
                      PROTO_FLOAT_FIELD(ShotType, &s, health_regen_rate));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "击破前移开准星时，目标恢复生命的速度。设为 1 表示"
        "恢复速度与命中时的扣血速度相同。");

    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("击破宽限时间")
                          .set_step(0.01, 0.05)
                          .set_min(0.01)
                          .set_max(5)
                          .set_default(0.10)
                          .set_is_optional()
                          .set_width(char_x * 10),
                      PROTO_FLOAT_FIELD(ShotType, &s, remove_if_below_health_seconds));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "当剩余生命低于指定阈值（以秒计）时，会播放击破音效。"
        "此后移开准星，目标即被移除，"
        "并按已造成的伤害计分。");

    ImGui::InputBool("仅完整击破计分", PROTO_BOOL_FIELD(ShotType, &s, no_partial_kills));
  }
}

void InitializeScenarioType(ScenarioDef& def, ScenarioDef::TypeCase scenario_type) {
  auto target_placement = GetTargetPlacementStrategy(def);
  switch (scenario_type) {
    case ScenarioDef::kStaticDef:
      def.mutable_static_def();
      break;
    case ScenarioDef::kWaypointDef:
      def.mutable_waypoint_def();
      break;
    case ScenarioDef::kWallWanderDef:
      def.mutable_wall_wander_def();
      break;
    case ScenarioDef::kCenteringDef:
      def.mutable_centering_def();
      break;
    case ScenarioDef::kAngleStrafeDef:
      def.mutable_angle_strafe_def();
      break;
    case ScenarioDef::kStrafeDef:
      def.mutable_strafe_def();
      break;
    case ScenarioDef::kBounceDef:
      def.mutable_bounce_def();
      break;
    case ScenarioDef::kLinearDef:
      def.mutable_linear_def();
      break;
    case ScenarioDef::kBarrelDef: {
      def.mutable_barrel_def();
      if (!def.room().has_barrel_room()) {
        *def.mutable_room() = GetDefaultBarrelRoom();
      }
      break;
    }
    case ScenarioDef::kWallArcDef: {
      def.mutable_wall_arc_def();
      def.clear_target_def();
      def.mutable_target_def()->set_num_targets(1);
      auto* p = def.mutable_target_def()->add_profiles();
      p->set_speed(100);
      p->set_acceleration(160);

      def.clear_shot_type();
      def.mutable_shot_type()->set_tracking_invincible(true);
      break;
    }
    case ScenarioDef::kCircleDef:
      def.mutable_circle_def();
      break;
    case ScenarioDef::kSineDef:
      def.mutable_sine_def();
      break;
    case ScenarioDef::kReferenceDef:
      def.clear_level_overrides();
      def.clear_score_targets();
      def.clear_overrides();
      def.mutable_reference_def();
      break;
    case ScenarioDef::TYPE_NOT_SET:
      break;
  }

  if (target_placement.regions_size() > 0) {
    auto maybe_strat = GetTargetPlacementStrategyField(&def);
    if (maybe_strat) {
      *maybe_strat->get_mutable() = target_placement;
    }
  }
}

void DrawScenarioTypeTabs(ScenarioDef& def, Application* app) {
  auto scenario_type = def.type_case();
  if (scenario_type == ScenarioDef::kStrafeDef) {
    auto* d = def.mutable_strafe_def();
    DrawStrafeTabs(def);
    if (IsDefaultInstance(d->relative_bounds())) {
      d->clear_relative_bounds();
    }
    if (IsDefaultInstance(d->bounds())) {
      d->clear_bounds();
    }
  }
  if (scenario_type == ScenarioDef::kCenteringDef) {
    if (ImGui::BeginTabItem("定线跟踪")) {
      ImGui::BeginChild("CenteringContent");
      DrawCenteringEditor(*def.mutable_centering_def());
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
  }
  if (scenario_type == ScenarioDef::kAngleStrafeDef) {
    if (ImGui::BeginTabItem("斜向变向")) {
      ImGui::BeginChild("StrafeContent");
      ImGui::Spacing();
      DrawAngleStrafeEditor(*def.mutable_angle_strafe_def());
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
    DrawStrafeTabs(def);
  }
  if (scenario_type == ScenarioDef::kBounceDef) {
    auto* d = def.mutable_bounce_def();
    if (ImGui::BeginTabItem("弹跳")) {
      ImGui::BeginChild("BounceContent");
      ImGui::Spacing();
      DrawBounceEditor(*d);
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
    DrawStrafeTabs(def);
    if (IsDefaultInstance(d->relative_bounds())) {
      d->clear_relative_bounds();
    }
    if (IsDefaultInstance(d->bounds())) {
      d->clear_bounds();
    }
  }
  if (scenario_type == ScenarioDef::kLinearDef) {
    if (ImGui::BeginTabItem("直线")) {
      ImGui::BeginChild("LinearContent");
      ImGui::Spacing();
      DrawLinearEditor(*def.mutable_linear_def());
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
  }
  if (scenario_type == ScenarioDef::kBarrelDef) {
    if (ImGui::BeginTabItem("桶形")) {
      ImGui::BeginChild("BarrelContent");
      ImGui::Spacing();
      DrawBarrelEditor(def);
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
  }
  if (scenario_type == ScenarioDef::kWallArcDef) {
    if (ImGui::BeginTabItem("弧线")) {
      ImGui::BeginChild("WallArcContent");
      ImGui::Spacing();
      DrawWallArcEditor(*def.mutable_wall_arc_def());
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
  }
  if (scenario_type == ScenarioDef::kWallWanderDef) {
    if (ImGui::BeginTabItem("游走")) {
      ImGui::BeginChild("WallWanderContent");
      ImGui::Spacing();
      DrawWallWanderEditor(*def.mutable_wall_wander_def());
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
  }
  if (scenario_type == ScenarioDef::kCircleDef) {
    if (ImGui::BeginTabItem("圆形")) {
      ImGui::BeginChild("CircleContent");
      ImGui::Spacing();
      DrawCircleEditor(*def.mutable_circle_def());
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
  }
  if (scenario_type == ScenarioDef::kSineDef) {
    if (ImGui::BeginTabItem("正弦")) {
      ImGui::BeginChild("SineContent");
      ImGui::Spacing();
      DrawSineEditor(*def.mutable_sine_def());
      ImGui::EndChild();
      ImGui::EndTabItem();
    }
  }
}

void DrawReferenceEditor(ScenarioDef& def,
                         Application* app,
                         std::string* error_message_out,
                         bool* editing_room) {
  // Make sure only the appropriate fields are set on the def.
  ScenarioDef old_def = def;

  float char_x = ImGui::GetDefaultCharSizeX();

  def = {};
  if (old_def.has_level_overrides()) {
    *def.mutable_level_overrides() = old_def.level_overrides();
  }
  if (old_def.has_score_targets()) {
    *def.mutable_score_targets() = old_def.score_targets();
  }
  *def.mutable_overrides() = old_def.overrides();
  *def.mutable_reference_def() = old_def.reference_def();

  ReferenceScenarioDef& r = *def.mutable_reference_def();
  ImGui::AlignTextToFramePadding();
  ImGui::Text("场景");
  ImGui::SameLine();
  ImGui::HelpMarker("要引用的场景名称");
  ImGui::SameLine();

  if (app != nullptr) {
    ScenarioSearchInput(*app, r.mutable_scenario_name());
    bool has_referenced_scenario =
        app->scenario_manager().GetScenario(r.scenario_name()).has_value();
    if (has_referenced_scenario) {
      ImGui::SameLine();
      if (ImGui::Button(icons::kOpenInNew)) {
        // TODO: confirmation dialog and check if there are actual edits.
        app->scenario_manager().SetCurrentScenario(r.scenario_name());
        app->PopCurrentScreen();
        ScenarioEditorOptions opts;
        opts.scenario_name = r.scenario_name();
        app->PushNextScreen(CreateScenarioEditorScreen(opts));
      }
      ImGui::HelpTooltip("转到引用的场景。当前编辑内容将丢失。");
    }
  } else {
    ImGui::InputText("##ScenarioReference", r.mutable_scenario_name());
  }

  ImGui::SpacedSeparator();

  ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("目标数量")
                      .set_is_optional()
                      .set_default(3)
                      .set_min(1)
                      .set_step(1, 5)
                      .set_width(char_x * 12),
                  PROTO_INT_FIELD(ReferenceScenarioDef, &r, num_targets));

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("目标半径")
                        .set_is_optional()
                        .set_default(2)
                        .set_min(0.01)
                        .set_step(0.05, 0.5)
                        .set_width(char_x * 12),
                    PROTO_FLOAT_FIELD(ReferenceScenarioDef, &r, explicit_target_radius));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "指定目标半径，可为基础等级"
      "设定固定的目标大小。");

  if (app != nullptr) {
    bool has_room = r.has_room();
    ImGui::InputBool("更改房间", CreateBoolField(&has_room));
    if (has_room) {
      if (!r.has_room()) {
        // Initialize room
        auto parent = app->scenario_manager().GetEvaluatedScenarioDef(r.scenario_name());
        if (parent) {
          *r.mutable_room() = parent->room();
        } else {
          *r.mutable_room() = GetDefaultSimpleRoom();
        }
      }
      ImGui::SameLine();
      if (ImGui::Button(std::format("{} 房间", icons::kEdit))) {
        *editing_room = true;
      }
    } else {
      r.clear_room();
    }
  }

  ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("水平视野")
                        .set_is_optional()
                        .set_step(1, 5)
                        .set_min(1)
                        .set_default(103)
                        .set_width(char_x * 10),
                    PROTO_FLOAT_FIELD(ReferenceScenarioDef, &r, horizontal_fov));

  ImGui::SpacedSeparator();

  if (app != nullptr) {
    if (ImGui::Button("应用")) {
      auto parent = app->scenario_manager().GetEvaluatedScenarioDef(r.scenario_name());
      if (parent) {
        ScenarioDef baked_def = *parent;
        ApplyReferenceFieldOverrides(def, &baked_def);
        def = ApplyScenarioOverrides(baked_def);
      } else {
        *error_message_out =
            std::format("引用的场景“{}”无效。", r.scenario_name());
      }
    }
    ImGui::SameLine();
    ImGui::HelpMarker("展开并解除引用，转换为具有相同设置的普通场景。");
  }
}

}  // namespace aim
