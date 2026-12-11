#pragma once

#include <string>

#include "aim/common/collections.h"
#include "aim/common/field.h"
#include "aim/common/imgui_ext.h"
#include "aim/common/proto_util.h"
#include "aim/common/simple_types.h"
#include "aim/proto/scenario.pb.h"
#include "google/protobuf/message.h"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

namespace aim {

// Old and new index have changed places. Any reference to either in the list should be swapped for
// the other.
static void UpdateIndicesInOrderList(google::protobuf::RepeatedField<int>* order_list,
                                     int old_index,
                                     int new_index) {
  for (int i = 0; i < order_list->size(); ++i) {
    int value = order_list->at(i);
    if (value == old_index) {
      (*order_list)[i] = new_index;
    } else if (value == new_index) {
      (*order_list)[i] = old_index;
    }
  }
}

static void UpdateIndicesInOrderLists(PtrField<ProfileListInfo>& info,
                                      int old_index,
                                      int new_index) {
  if (info.has()) {
    auto* mut = info.get_mutable();
    UpdateIndicesInOrderList(mut->mutable_start_order(), old_index, new_index);
    UpdateIndicesInOrderList(mut->mutable_explicit_order(), old_index, new_index);
  }
}

template <typename T>
void DrawOrderListEditor(const std::string& type_name,
                         google::protobuf::RepeatedField<int>* order_list,
                         google::protobuf::RepeatedPtrField<T>* profile_list,
                         float char_x) {
  if (order_list->size() == 0) {
    order_list->Add(0);
  }
  int remove_at_i = -1;
  int insert_at_i = -1;
  for (int i = 0; i < order_list->size(); ++i) {
    ImGui::IdGuard lid("Order", i);
    int number = order_list->at(i);
    int max_index = std::max<int>(0, profile_list->size() - 1);
    ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId(type_name)
                        .set_step(1, 1)
                        .set_range(0, max_index)
                        .set_width(char_x * 8),
                    CreateIntField(&number));
    order_list->Set(i, number);

    const char* item_menu_id = "order_list_item_menu";
    if (ImGui::BeginPopupContextItem(item_menu_id)) {
      if (ImGui::Selectable("在上方插入")) {
        insert_at_i = i;
      }
      if (ImGui::Selectable("在下方插入")) {
        insert_at_i = i + 1;
      }
      ImGui::Separator();
      if (ImGui::Selectable("删除")) {
        remove_at_i = i;
      }
      ImGui::EndPopup();
    }
    ImGui::SameLine();
    if (ImGui::MenuButton()) {
      ImGui::OpenPopup(item_menu_id);
    }

    if (IsValidIndex(*profile_list, number)) {
      auto& profile = profile_list->at(number);
      if (profile.info().description().size() > 0) {
        ImGui::SameLine();
        ImGui::TextDisabled(profile.info().description());
      }
    }
  }
  if (ImGui::Button("添加##Order")) {
    order_list->Add(0);
  }
  if (remove_at_i >= 0) {
    order_list->erase(order_list->begin() + remove_at_i);
  }
  if (insert_at_i >= 0) {
    InsertAtIndex(order_list, 0, insert_at_i);
  }
}

template <typename T, typename DrawFn>
void DrawProfileList(const std::string& id,
                     const std::string& type_name,
                     PtrField<ProfileListInfo> profile_list_info_field,
                     google::protobuf::RepeatedPtrField<T>* profile_list,
                     DrawFn&& draw_profile_fn) {
  ImGui::IdGuard cid(id);
  float char_x = ImGui::GetDefaultCharSizeX();

  ProfileListInfo* profile_list_info = profile_list_info_field.get_mutable();
  google::protobuf::RepeatedField<int>* order_list = profile_list_info->mutable_explicit_order();

  bool use_order = order_list->size() > 0;
  ImGui::InputBool(std::format("指定{}选择顺序", type_name),
                   CreateBoolField(&use_order));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "指定选择各配置的顺序。例如，0、1 表示"
      "交替选择第一项和第二项。");
  if (use_order) {
    ImGui::Indent();
    DrawOrderListEditor(type_name, order_list, profile_list, char_x);
    ImGui::Unindent();
  } else {
    order_list->Clear();
  }

  ImGui::SpacedSeparator();

  google::protobuf::RepeatedField<int>* start_order_list = profile_list_info->mutable_start_order();
  bool has_start_order = start_order_list->size() > 0;
  ImGui::InputBool(std::format("{}初始选择顺序", type_name),
                   CreateBoolField(&has_start_order));
  ImGui::SameLine();
  ImGui::HelpMarker(
      "指定开始时选择各配置的顺序。"
      "选完后恢复常规选择方式。");
  if (has_start_order) {
    ImGui::Indent();
    ImGui::IdGuard start_order_cid("StartOrderList");
    DrawOrderListEditor(type_name, start_order_list, profile_list, char_x);
    ImGui::Unindent();
  } else {
    start_order_list->Clear();
  }

  bool use_weights = order_list->size() == 0 && profile_list->size() > 1;
  int remove_at_i = -1;
  int move_up_i = -1;
  int move_down_i = -1;
  int copy_i = -1;

  float total_weight = 0;
  for (int i = 0; i < profile_list->size(); ++i) {
    auto* p = &profile_list->at(i);
    total_weight += p->info().weight();
  }

  bool all_missing_weight = true;
  for (int i = 0; i < profile_list->size(); ++i) {
    auto* p = &profile_list->at(i);
    if (p->info().has_weight()) {
      all_missing_weight = false;
      break;
    }
  }

  for (int i = 0; i < profile_list->size(); ++i) {
    ImGui::IdGuard lid(type_name, i);
    auto* p = &profile_list->at(i);
    ImGui::SpacedSeparator();
    ImGui::AlignTextToFramePadding();
    ImGui::TextFmt("{} #{}", type_name, i);
    const char* item_menu_id = "profile_item_menu";
    if (ImGui::BeginPopupContextItem(item_menu_id)) {
      if (ImGui::Selectable("上移")) {
        move_up_i = i;
      }
      if (ImGui::Selectable("下移")) {
        move_down_i = i;
      }
      if (ImGui::Selectable("复制")) {
        copy_i = i;
      }
      ImGui::Separator();
      if (ImGui::Selectable("删除")) {
        remove_at_i = i;
      }
      ImGui::EndPopup();
    }
    ImGui::OpenPopupOnItemClick(item_menu_id, ImGuiPopupFlags_MouseButtonRight);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(char_x * 22);
    ImGui::InputText("##DescriptionInput", p->mutable_info()->mutable_description());
    ImGui::SameLine();
    if (ImGui::MenuButton()) {
      ImGui::OpenPopup(item_menu_id);
    }

    ImGui::Indent();
    if (use_weights) {
      auto weight_params = ImGui::InputFloatParams::WithLabelAsId("选择权重")
                               .set_step(1, 5)
                               .set_min(0)
                               .set_width(char_x * 10);
      if (all_missing_weight) {
        weight_params.set_default(1);
      }
      ImGui::InputFloat(weight_params, PROTO_FLOAT_FIELD(ProfileInfo, p->mutable_info(), weight));

      if (total_weight > 0) {
        ImGui::SameLine();
        float weight_percent = (p->info().weight() / total_weight) * 100;
        ImGui::TextDisabled("%.0f%%", weight_percent);
      }

      ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("下一项配置")
                          .set_step(1, 2)
                          .set_min(0)
                          .set_default(1)
                          .set_is_optional()
                          .set_width(char_x * 10),
                      PROTO_INT_FIELD(ProfileInfo, p->mutable_info(), next_profile));
      ImGui::SameLine();
      ImGui::HelpMarker("选中此配置后，接下来总是选择指定的配置。");

      if (p->mutable_info()->has_next_profile()) {
        ImGui::Indent();
        ImGui::InputFloat(
            ImGui::InputFloatParams::WithLabelAsId("选择下一项的概率")
                .set_is_optional()
                .set_step(1, 10)
                .set_min(1)
                .set_default(50)
                .set_width(char_x * 10),
            PROTO_PERCENT_FIELD(ProfileInfo, p->mutable_info(), next_profile_percent));
        ImGui::SameLine();
        ImGui::HelpMarker(
            "按此概率选择指定的下一项配置。"
            "未选中时按权重选择。");

        if (p->mutable_info()->has_next_profile_percent()) {
          ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("备选配置")
                              .set_step(1, 2)
                              .set_min(0)
                              .set_default(1)
                              .set_is_optional()
                              .set_width(char_x * 10),
                          PROTO_INT_FIELD(ProfileInfo, p->mutable_info(), fallback_next_profile));
          ImGui::SameLine();
          ImGui::HelpMarker("未选中“下一项配置”时使用此配置。");
        } else {
          p->mutable_info()->clear_fallback_next_profile();
        }

        ImGui::Unindent();
      } else {
        p->mutable_info()->clear_next_profile_percent();
        p->mutable_info()->clear_fallback_next_profile();
      }

      ImGui::InputInt(ImGui::InputIntParams::WithLabelAsId("选择间隔")
                          .set_step(1, 2)
                          .set_min(1)
                          .set_default(2)
                          .set_is_optional()
                          .set_width(char_x * 10),
                      PROTO_INT_FIELD(ProfileInfo, p->mutable_info(), min_selection_gap));
      ImGui::SameLine();
      ImGui::HelpMarker(
          "限制同一配置被选中的频率。设为 2 表示必须先选中"
          "另外两项配置，才能再次选中这一项。");

    } else {
      p->mutable_info()->clear_weight();
      p->mutable_info()->clear_next_profile();
    }

    if (IsDefaultInstance(p->info())) {
      p->clear_info();
    }

    draw_profile_fn(&profile_list->at(i));
    ImGui::Unindent();
  }

  if (remove_at_i >= 0) {
    profile_list->erase(profile_list->begin() + remove_at_i);
  } else if (move_up_i > 0) {
    int i1 = move_up_i;
    int i2 = move_up_i - 1;
    std::swap((*profile_list)[i1], (*profile_list)[i2]);
    UpdateIndicesInOrderLists(profile_list_info_field, i1, i2);
  } else if (move_down_i >= 0) {
    int i1 = move_down_i;
    int i2 = move_down_i + 1;
    if (i2 < profile_list->size()) {
      std::swap((*profile_list)[i1], (*profile_list)[i2]);
      UpdateIndicesInOrderLists(profile_list_info_field, i1, i2);
    }
  } else if (copy_i >= 0) {
    *profile_list->Add() = (*profile_list)[copy_i];
  }

  if (ImGui::Button(std::format("添加{}", type_name))) {
    auto* item = profile_list->Add();
    if (use_weights) {
      item->mutable_info()->set_weight(1);
    }
  }

  if (IsDefaultInstance(*profile_list_info)) {
    profile_list_info_field.clear();
  }
}

}  // namespace aim
