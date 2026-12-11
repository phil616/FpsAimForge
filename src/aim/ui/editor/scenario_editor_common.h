#pragma once

#include <string>
#include <utility>
#include <vector>

#include "aim/common/field.h"
#include "aim/common/imgui_ext.h"
#include "aim/proto/common.pb.h"
#include "aim/proto/scenario.pb.h"
#include "aim/scenario/scenario_util.h"
#include "aim/ui/ui_screen.h"

namespace aim {

struct BoundsDimensions {
  bool draw_width = true;
  bool draw_height = true;
  bool draw_depth = true;
};

bool BeginMaybeEditedTabItem(std::string name, bool edited = false);

ImGui::InputFloatParams GetDefaultMultiplierInputParams(const std::string& label);

void DrawRegionLengthEditor(const std::string& id,
                            RegionLength::TypeCase default_type,
                            RegionLength* length,
                            float default_value = 0,
                            bool is_point = false);
void DrawRegionLengthPointEditor(const std::string& id,
                                 RegionLength::TypeCase default_type,
                                 RegionLength* length);
void DrawJitteredRegionLengthEditor(const std::string& id,
                                    RegionLength::TypeCase default_type,
                                    RegionLength* length,
                                    RegionLength* jitter_length,
                                    float default_value);
void DrawOptionalJitteredRegionLengthEditor(const std::string& id,
                                            RegionLength::TypeCase default_type,
                                            PtrField<RegionLength> length,
                                            PtrField<RegionLength> jitter_length,
                                            float default_value);
void DrawOptionalRegionLengthEditor(const std::string& id,
                                    RegionLength::TypeCase default_type,
                                    PtrField<RegionLength> length,
                                    float default_value);

void DrawRegionVec2Editor(const std::string& id, RegionVec2* v);
void DrawOptionalRegionVec2Editor(const std::string& id, PtrField<RegionVec2> field);

void DrawTargetPlacementStrategyEditor(const std::string& id,
                                       TargetPlacementStrategy* s,
                                       bool support_depth = true);

void DrawBoundsEditor(const std::string& id, Bounds* bounds, BoundsDimensions dimensions = {});

void VectorEditor(ImGui::InputFloatParams params, StoredVec3* v);

void DrawOverridesEditor(const char* id, ScenarioOverrides* overrides, bool is_levels = false);

inline const std::vector<std::pair<Room::TypeCase, std::string>> kRoomTypes{
    {Room::kSimpleRoom, "长方体"},
    {Room::kCylinderRoom, "圆柱"},
    {Room::kBarrelRoom, "桶形"},
};

inline const std::vector<std::pair<RegionLength::TypeCase, std::string>> kRegionLengthTypes{
    {RegionLength::kValue, "数值"},
    {RegionLength::kXPercentValue, "宽度%"},
    {RegionLength::kYPercentValue, "高度%"},
    {RegionLength::kDepthPercentValue, "深度%"},
};

enum class TimeOrDistance { TIME, DISTANCE };
inline const std::vector<std::pair<TimeOrDistance, std::string>> kTimeOrDistance{
    {TimeOrDistance::DISTANCE, "距离"},
    {TimeOrDistance::TIME, "时间"},
};

inline const std::vector<std::pair<Direction, std::string>> kLeftRightDirections{
    {Direction::DIRECTION_POSITIVE, "右"},
    {Direction::DIRECTION_NEGATIVE, "左"},
    {Direction::DIRECTION_IN, "朝向中心"},
    {Direction::DIRECTION_OUT, "远离中心"},
    {Direction::DIRECTION_RANDOM, "随机"},
};

inline const std::vector<std::pair<Direction, std::string>> kUpDownDirections{
    {Direction::DIRECTION_POSITIVE, "上"},
    {Direction::DIRECTION_NEGATIVE, "下"},
    {Direction::DIRECTION_IN, "朝向中心"},
    {Direction::DIRECTION_OUT, "远离中心"},
    {Direction::DIRECTION_RANDOM, "随机"},
};

inline const std::vector<std::pair<Direction, std::string>> kForwardBackDirections{
    {Direction::DIRECTION_POSITIVE, "前"},
    {Direction::DIRECTION_NEGATIVE, "后"},
    {Direction::DIRECTION_IN, "朝向中心"},
    {Direction::DIRECTION_OUT, "远离中心"},
    {Direction::DIRECTION_RANDOM, "随机"},
};

inline const std::vector<std::pair<ShotType::TypeCase, std::string>> kShotTypes{
    {ShotType::kClickSingle, "点射"},
    {ShotType::kTrackingInvincible, "跟枪"},
    {ShotType::kTrackingKill, "切换目标"},
    {ShotType::kPoke, "瞄准触发"},
    {ShotType::kTrackingProximity, "中心跟踪"},
    {ShotType::kPokeInstant, "即时触发"},
    {ShotType::kClickMulti, "多次点射"},
};
extern const std::unordered_map<ShotType::TypeCase, std::string> kShotTypeDisplayNameMap;

inline const std::vector<std::pair<ScenarioDef::TypeCase, std::string>> kScenarioTypes{
    {ScenarioDef::kStaticDef, "静止"},
    {ScenarioDef::kStrafeDef, "变向"},
    {ScenarioDef::kBounceDef, "弹跳"},
    {ScenarioDef::kLinearDef, "直线"},
    {ScenarioDef::kReferenceDef, "引用"},
    {ScenarioDef::kWallWanderDef, "墙面游走"},
    {ScenarioDef::kCenteringDef, "定线跟踪"},
    {ScenarioDef::kWaypointDef, "路径点"},
    {ScenarioDef::kBarrelDef, "桶形"},
    {ScenarioDef::kCircleDef, "圆形"},
    {ScenarioDef::kWallArcDef, "墙面弧线"},
    {ScenarioDef::kSineDef, "正弦"},
    {ScenarioDef::kAngleStrafeDef, "斜向变向"},
};
extern const std::unordered_map<ScenarioDef::TypeCase, std::string> kScenarioTypeDisplayNameMap;

inline const std::vector<std::pair<TargetRegion::TypeCase, std::string>> kRegionTypes{
    {TargetRegion::kRectangle, "矩形"},
    {TargetRegion::kCircle, "圆形"},
    {TargetRegion::kEllipse, "椭圆"},
    {TargetRegion::kPoint, "点"},
};

void DrawScoreTargetsEditor(PtrField<ScoreTargets> score_targets);

}  // namespace aim
