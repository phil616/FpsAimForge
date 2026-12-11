#include "scenario_editor_common.h"

#include <functional>

#include "aim/common/field.h"
#include "aim/common/imgui_ext.h"
#include "aim/ui/editor/profile_list_editor.h"
#include "imgui.h"

namespace aim {
namespace {

template <typename T>
std::unordered_map<T, std::string> BuildDisplayNameMap(
    const std::vector<std::pair<T, std::string>>& values) {
  std::unordered_map<T, std::string> result;
  for (const auto& entry : values) {
    result[entry.first] = entry.second;
  }
  return result;
}

void DrawTargetRegion(float char_x, bool support_depth, TargetRegion* region) {
  if (region->type_case() == TargetRegion::TYPE_NOT_SET) {
    region->mutable_rectangle();
  }
  auto region_type = region->type_case();
  ImGui::SimpleTypeDropdown("RegionTypeDropdown", &region_type, kRegionTypes, char_x * 15);

  bool is_point = region_type == TargetRegion::kPoint;
  if (is_point) {
    DrawRegionVec2Editor("点", region->mutable_point());
  }

  if (region_type == TargetRegion::kRectangle) {
    auto* t = region->mutable_rectangle();
    ImGui::AlignTextToFramePadding();
    ImGui::Text("宽度");
    ImGui::SameLine();
    DrawRegionLengthEditor("宽度", RegionLength::kXPercentValue, t->mutable_x_length(), 90);

    ImGui::AlignTextToFramePadding();
    ImGui::Text("高度");
    ImGui::SameLine();
    DrawRegionLengthEditor("高度", RegionLength::kYPercentValue, t->mutable_y_length(), 90);

    bool use_inner = t->has_inner_x_length() || t->has_inner_y_length();
    ImGui::InputBool("排除内部矩形", CreateBoolField(&use_inner));
    if (use_inner) {
      ImGui::IdGuard lid("InnerInputs");
      ImGui::Indent();

      ImGui::AlignTextToFramePadding();
      ImGui::Text("宽度");
      ImGui::SameLine();
      DrawRegionLengthEditor(
          "InnerWidth", RegionLength::kXPercentValue, t->mutable_inner_x_length(), 25);

      ImGui::AlignTextToFramePadding();
      ImGui::Text("高度");
      ImGui::SameLine();
      DrawRegionLengthEditor(
          "InnerHeight", RegionLength::kYPercentValue, t->mutable_inner_y_length(), 25);

      ImGui::Unindent();
    } else {
      t->clear_inner_x_length();
      t->clear_inner_y_length();
    }
  }

  if (region_type == TargetRegion::kCircle) {
    auto* t = region->mutable_circle();
    ImGui::AlignTextToFramePadding();
    ImGui::Text("直径");
    ImGui::SameLine();
    DrawRegionLengthEditor("直径", RegionLength::kXPercentValue, t->mutable_diameter(), 90);

    // TODO: Optional region length
    ImGui::AlignTextToFramePadding();
    ImGui::Text("排除内圈");
    ImGui::SameLine();
    DrawOptionalRegionLengthEditor(
        "InnerDiameter",
        RegionLength::kXPercentValue,
        PROTO_PTR_FIELD(RegionLength, CircleTargetRegion, t, inner_diameter),
        25);
  }

  if (region_type == TargetRegion::kEllipse) {
    auto* t = region->mutable_ellipse();
    ImGui::AlignTextToFramePadding();
    ImGui::Text("X 轴直径");
    ImGui::SameLine();
    DrawRegionLengthEditor("XDiameter", RegionLength::kXPercentValue, t->mutable_x_diameter(), 90);

    ImGui::AlignTextToFramePadding();
    ImGui::Text("Y 轴直径");
    ImGui::SameLine();
    DrawRegionLengthEditor("YDiameter", RegionLength::kYPercentValue, t->mutable_y_diameter(), 90);
  }

  if (support_depth) {
    ImGui::AlignTextToFramePadding();
    ImGui::Text("深度");
    ImGui::SameLine();
    DrawOptionalJitteredRegionLengthEditor(
        "深度",
        RegionLength::kDepthPercentValue,
        PROTO_PTR_FIELD(RegionLength, TargetRegion, region, depth),
        PROTO_PTR_FIELD(RegionLength, TargetRegion, region, depth_jitter),
        0);
    ImGui::SameLine();
    ImGui::HelpMarker(
        "从墙面朝相机方向的距离。"
        "数值越大，离墙越远。");
  } else {
    region->clear_depth();
    region->clear_depth_jitter();
  }

  ImGui::AlignTextToFramePadding();
  ImGui::Text("固定距离");
  ImGui::SameLine();
  DrawOptionalJitteredRegionLengthEditor(
      "FixedDistanceInput",
      RegionLength::kXPercentValue,
      PROTO_PTR_FIELD(RegionLength, TargetRegion, region, fixed_distance_from_last_target),
      PROTO_PTR_FIELD(RegionLength, TargetRegion, region, fixed_distance_from_last_target_jitter),
      10);
  ImGui::SameLine();
  ImGui::HelpMarker(
      "新目标与上一个添加的目标保持固定距离。");

  if (!is_point) {
    bool use_offsets = region->has_x_offset() || region->has_y_offset();
    ImGui::InputBool("偏移", CreateBoolField(&use_offsets));
    if (use_offsets) {
      ImGui::Indent();
      ImGui::AlignTextToFramePadding();
      ImGui::Text("X 轴偏移");
      ImGui::SameLine();
      DrawRegionLengthPointEditor(
          "XOffset", RegionLength::kXPercentValue, region->mutable_x_offset());

      ImGui::AlignTextToFramePadding();
      ImGui::Text("Y 轴偏移");
      ImGui::SameLine();
      DrawRegionLengthPointEditor(
          "YOffset", RegionLength::kYPercentValue, region->mutable_y_offset());
      ImGui::Unindent();
    } else {
      region->clear_x_offset();
      region->clear_y_offset();
    }
  } else {
    // No offset allowed. Ensure it is cleared.
    region->clear_x_offset();
    region->clear_y_offset();
  }
}

}  // namespace

void SetRegionLengthValue(RegionLength* length, RegionLength::TypeCase type, float value) {
  switch (type) {
    case RegionLength::kValue:
      length->set_value(value);
      return;
    case RegionLength::kDepthPercentValue:
      length->set_depth_percent_value(value / 100.0f);
      return;
    case RegionLength::kXPercentValue:
      length->set_x_percent_value(value / 100.0f);
      return;
    case RegionLength::kYPercentValue:
      length->set_y_percent_value(value / 100.0f);
      return;
    case RegionLength::TYPE_NOT_SET:
      return;
  }
}

float GetRegionLengthValue(RegionLength* length) {
  switch (length->type_case()) {
    case RegionLength::kValue:
      return length->value();
    case RegionLength::kDepthPercentValue:
      return length->depth_percent_value() * 100;
    case RegionLength::kXPercentValue:
      return length->x_percent_value() * 100;
    case RegionLength::kYPercentValue:
      return length->y_percent_value() * 100;
    case RegionLength::TYPE_NOT_SET:
      return 0;
  }
  return 0;
}

void DrawRegionLengthEditor(const std::string& id,
                            RegionLength::TypeCase default_type,
                            RegionLength* length,
                            float default_value,
                            bool is_point) {
  float char_x = ImGui::GetDefaultCharSizeX();
  float value = GetRegionLengthValue(length);
  RegionLength::TypeCase type = length->type_case();
  if (type == RegionLength::TYPE_NOT_SET) {
    type = default_type;
    value = default_value;
  }
  ImGui::IdGuard cid(id);

  Field<float> field = CreateFloatField(&value);
  auto params = ImGui::InputFloatParams("ValueInput").set_step(1, 5).set_width(char_x * 9);
  if (!is_point) {
    params.set_min(0);
  }
  ImGui::InputFloat(params, field);

  ImGui::SameLine();
  bool type_changed =
      ImGui::SimpleTypeDropdown("TypeDropdown", &type, kRegionLengthTypes, char_x * 8);

  SetRegionLengthValue(length, type, field.get());
}

void DrawRegionLengthPointEditor(const std::string& id,
                                 RegionLength::TypeCase default_type,
                                 RegionLength* length) {
  return DrawRegionLengthEditor(id, default_type, length, 0, /*is_point=*/true);
}

void DrawJitteredRegionLengthEditor(const std::string& id,
                                    RegionLength::TypeCase default_type,
                                    RegionLength* length,
                                    RegionLength* jitter_length,
                                    float default_value) {
  float char_x = ImGui::GetDefaultCharSizeX();
  float value = GetRegionLengthValue(length);
  float jitter_value = GetRegionLengthValue(jitter_length);
  RegionLength::TypeCase type = length->type_case();
  if (type == RegionLength::TYPE_NOT_SET) {
    type = default_type;
    value = default_value;
  }
  ImGui::IdGuard cid(id);

  Field<float> field = CreateFloatField(&value);
  Field<float> jitter_field = CreateFloatField(&jitter_value);

  auto params = ImGui::InputFloatParams("ValueInput").set_step(1, 5).set_width(char_x * 9);

  ImGui::InputFloat(params, field);
  ImGui::SameLine();
  ImGui::Text("+/-");
  ImGui::SameLine();
  params.set_id("JitteredValueInput").set_step(0.5, 2.5);
  ImGui::InputFloat(params, jitter_field);

  ImGui::SameLine();
  bool type_changed =
      ImGui::SimpleTypeDropdown("TypeDropdown", &type, kRegionLengthTypes, char_x * 8);

  SetRegionLengthValue(length, type, field.get());
  SetRegionLengthValue(jitter_length, type, jitter_field.get());
}

void DrawOptionalJitteredRegionLengthEditor(const std::string& id,
                                            RegionLength::TypeCase default_type,
                                            PtrField<RegionLength> length,
                                            PtrField<RegionLength> jitter_length,
                                            float default_value) {
  ImGui::IdGuard cid(id);
  bool has_value = length.has();
  ImGui::Checkbox("##UseRegionLength", &has_value);
  if (has_value) {
    ImGui::SameLine();
    DrawJitteredRegionLengthEditor("RegionLength",
                                   default_type,
                                   length.get_mutable(),
                                   jitter_length.get_mutable(),
                                   default_value);
  } else {
    length.clear();
    jitter_length.clear();
  }
}

void DrawOptionalRegionLengthEditor(const std::string& id,
                                    RegionLength::TypeCase default_type,
                                    PtrField<RegionLength> length,
                                    float default_value) {
  ImGui::IdGuard cid(id);
  bool has_value = length.has();
  ImGui::Checkbox("##UseRegionLength", &has_value);
  if (has_value) {
    ImGui::SameLine();
    DrawRegionLengthEditor("RegionLength", default_type, length.get_mutable(), default_value);
  } else {
    length.clear();
  }
}

void DrawRegionVec2Editor(const std::string& id, RegionVec2* v) {
  ImGui::IdGuard cid(id);
  ImGui::AlignTextToFramePadding();
  ImGui::Text("x");
  ImGui::SameLine();
  DrawRegionLengthPointEditor("X" + id, RegionLength::kXPercentValue, v->mutable_x());
  ImGui::AlignTextToFramePadding();
  ImGui::Text("y");
  ImGui::SameLine();
  DrawRegionLengthPointEditor("Y" + id, RegionLength::kYPercentValue, v->mutable_y());
}

void DrawOptionalRegionVec2Editor(const std::string& id, PtrField<RegionVec2> field) {
  ImGui::IdGuard cid(id);

  bool has_value = field.has();
  ImGui::Checkbox("##UseRegionVec2", &has_value);
  if (has_value) {
    ImGui::Indent();
    DrawRegionVec2Editor("RegionVec2", field.get_mutable());
    ImGui::Unindent();
  } else {
    field.clear();
  }
}

void VectorEditor(ImGui::InputFloatParams params, StoredVec3* v) {
  ImGui::IdGuard cid(params.id);

  ImGui::InputFloat(params.set_label("X").set_id("##XInput"), PROTO_FLOAT_FIELD(StoredVec3, v, x));

  ImGui::InputFloat(params.set_label("Y").set_id("##YInput"), PROTO_FLOAT_FIELD(StoredVec3, v, y));

  ImGui::InputFloat(params.set_label("Z").set_id("##ZInput"), PROTO_FLOAT_FIELD(StoredVec3, v, z));
}

void DrawTargetPlacementStrategyEditor(const std::string& id,
                                       TargetPlacementStrategy* s,
                                       bool support_depth) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid(id);
  if (s->regions_size() == 0) {
    s->add_regions();
  }

  ImGui::Text("目标位置");
  ImGui::Indent();
  DrawProfileList("RegionList",
                  "区域",
                  PROTO_PTR_FIELD(ProfileListInfo, TargetPlacementStrategy, s, regions_info),
                  s->mutable_regions(),
                  std::bind_front(&DrawTargetRegion, char_x, support_depth));
  ImGui::Unindent();

  ImGui::SpacedSeparator();

  ImGui::AlignTextToFramePadding();
  ImGui::Text("最小距离");
  ImGui::SameLine();

  DrawOptionalRegionLengthEditor(
      "MinDistanceInput",
      RegionLength::kXPercentValue,
      PROTO_PTR_FIELD(RegionLength, TargetPlacementStrategy, s, min_distance),
      1);
  ImGui::SameLine();
  ImGui::HelpMarker("目标之间的最小距离。");

  ImGui::AlignTextToFramePadding();
  ImGui::Text("X 轴最小距离");
  ImGui::SameLine();
  DrawOptionalRegionLengthEditor(
      "MinDistanceXInput",
      RegionLength::kXPercentValue,
      PROTO_PTR_FIELD(RegionLength, TargetPlacementStrategy, s, min_x_distance),
      1);
  ImGui::SameLine();
  ImGui::HelpMarker("目标之间沿 X 轴的最小水平距离。");

  ImGui::AlignTextToFramePadding();
  ImGui::Text("Y 轴最小距离");
  ImGui::SameLine();
  DrawOptionalRegionLengthEditor(
      "MinDistanceYInput",
      RegionLength::kYPercentValue,
      PROTO_PTR_FIELD(RegionLength, TargetPlacementStrategy, s, min_y_distance),
      1);
  ImGui::SameLine();
  ImGui::HelpMarker("目标之间沿 Y 轴的最小垂直距离。");

  ImGui::InputBool(
      "忽略上一个移除的目标",
      PROTO_BOOL_FIELD(TargetPlacementStrategy, s, min_distance_ignore_last_removed_target));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "检查新目标是否满足最小间距时，"
      "忽略上一个移除的目标。新目标可以出现在"
      "被替换目标的原位置。");
}

void DrawBoundsEditor(const std::string& id, Bounds* bounds, BoundsDimensions dimensions) {
  ImGui::IdGuard cid(id);
  ImGui::AlignTextToFramePadding();
  ImGui::Text("边界");
  ImGui::Indent();

  if (dimensions.draw_width) {
    ImGui::AlignTextToFramePadding();
    ImGui::Text("宽度");
    ImGui::SameLine();
    DrawOptionalRegionLengthEditor("宽度",
                                   RegionLength::kXPercentValue,
                                   PROTO_PTR_FIELD(RegionLength, Bounds, bounds, width),
                                   90);
  }

  if (dimensions.draw_height) {
    ImGui::AlignTextToFramePadding();
    ImGui::Text("高度");
    ImGui::SameLine();
    DrawOptionalRegionLengthEditor("高度",
                                   RegionLength::kYPercentValue,
                                   PROTO_PTR_FIELD(RegionLength, Bounds, bounds, height),
                                   90);
  }

  if (dimensions.draw_depth) {
    ImGui::AlignTextToFramePadding();
    ImGui::Text("深度");
    ImGui::SameLine();
    DrawOptionalRegionLengthEditor("深度",
                                   RegionLength::kDepthPercentValue,
                                   PROTO_PTR_FIELD(RegionLength, Bounds, bounds, depth),
                                   40);
  }
  ImGui::Unindent();
}

void DrawOverridesEditor(const char* id, ScenarioOverrides* overrides, bool is_levels) {
  float char_x = ImGui::GetDefaultCharSizeX();
  ImGui::IdGuard cid(id);
  const ImGui::InputFloatParams default_params =
      GetDefaultMultiplierInputParams("默认").set_is_optional().set_width(char_x * 10);
  ImGui::InputFloat(default_params.clone().set_id_and_label("目标半径倍率"),
                    PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, target_radius_multiplier));
  ImGui::InputFloat(default_params.clone().set_id_and_label("速度倍率"),
                    PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, speed_multiplier));
  ImGui::InputFloat(default_params.clone().set_id_and_label("加速度倍率"),
                    PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, acceleration_multiplier));
  /*
  // TODO: Not sure if these are implemented correctly or make sense. Maybe should have more
  // specific names.
  ImGui::InputFloat(default_params.clone().set_id_and_label("距离倍率"),
                    PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, distance_multiplier));
  */
  ImGui::InputFloat(default_params.clone().set_id_and_label("脉冲时长倍率"),
                    PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, growth_time_multiplier));
  ImGui::InputFloat(
      default_params.clone().set_id_and_label("移除延时倍率"),
      PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, remove_target_after_seconds_multiplier));

  ImGui::InputFloat(default_params.clone().set_id_and_label("配置时长倍率"),
                    PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, time_scale_multiplier));
  ImGui::SameLine();
  ImGui::HelpMarker("按此倍率调整变向和游走配置中的各项时间。");

  ImGui::InputFloat(
      default_params.clone().set_id_and_label("目标间最小距离倍率"),
      PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, min_distance_multiplier));
  ImGui::InputFloat(
      default_params.clone().set_id_and_label("距上一目标的固定距离倍率"),
      PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, fixed_distance_from_last_target_multiplier));
  ImGui::InputFloat(default_params.clone().set_id_and_label("墙面宽度倍率"),
                    PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, wall_width_multiplier));
  ImGui::InputFloat(default_params.clone().set_id_and_label("墙面高度倍率"),
                    PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, wall_height_multiplier));
  if (is_levels) {
    ImGui::InputFloat(ImGui::InputFloatParams::WithLabelAsId("等级偏移")
                          .set_step(1, 2)
                          .set_default(20)
                          .set_is_optional()
                          .set_width(char_x * 10),
                      PROTO_FLOAT_FIELD(ScenarioOverrides, overrides, level_offset));
    ImGui::SameLine();
    ImGui::HelpMarker(
        "计算等级时加上此偏移值。设为 2 时，基础场景"
        "相当于 L2。");
  }
}

ImGui::InputFloatParams GetDefaultMultiplierInputParams(const std::string& label) {
  return ImGui::InputFloatParams::WithLabelAsId(label)
      .set_step(0.01, 0.25)
      .set_min(0)
      .set_default(1);
}

const std::unordered_map<ScenarioDef::TypeCase, std::string> kScenarioTypeDisplayNameMap =
    BuildDisplayNameMap(kScenarioTypes);

const std::unordered_map<ShotType::TypeCase, std::string> kShotTypeDisplayNameMap =
    BuildDisplayNameMap(kShotTypes);

bool BeginMaybeEditedTabItem(std::string name, bool edited) {
  bool show = ImGui::BeginTabItem(std::format("{}{}###{}", name, edited ? "*" : "", name).c_str());
  if (show) {
    ImGui::Spacing();
  }
  return show;
}

void DrawScoreTargetsEditor(PtrField<ScoreTargets> score_targets) {
  float char_x = ImGui::GetDefaultCharSizeX();
  bool has_score_targets = score_targets.has();
  ImGui::InputBool("目标分数", CreateBoolField(&has_score_targets));
  if (has_score_targets) {
    ScoreTargets* t = score_targets.get_mutable();
    ImGui::SameLine();
    ImGui::InputFloat(ImGui::InputFloatParams("TargetScoreInput")
                          .set_default(75)
                          .set_min(0.1)
                          .set_step(1, 10)
                          .set_width(char_x * 12),
                      PROTO_FLOAT_FIELD(ScoreTargets, t, target_score));
  } else {
    score_targets.clear();
  }
  ImGui::SameLine();
  ImGui::HelpMarker(
      "达到目标分数评为 5.0，达到 95% 评为 4.0。"
      "之后每减少 5%，评级降低一级。");
}

}  // namespace aim
