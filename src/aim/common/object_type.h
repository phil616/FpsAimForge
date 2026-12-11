#pragma once

#include <cassert>
#include <string>

namespace aim {

enum class ObjectType : int {
  SCENARIO = 1,
  PLAYLIST = 2,
  THEME = 3,
  CROSSHAIR = 4,
  GUIDE = 5,
};

static std::string ObjectTypeToString(ObjectType t) {
  switch (t) {
    case ObjectType::PLAYLIST:
      return "训练列表";
    case ObjectType::SCENARIO:
      return "场景";
    case ObjectType::THEME:
      return "主题";
    case ObjectType::CROSSHAIR:
      return "准星";
    case ObjectType::GUIDE:
      return "指南";
    default:
      break;
  }

  assert(false && "Unhandled ObjectType");
  return "UnknownObjectType";
}

}  // namespace aim
