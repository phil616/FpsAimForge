#include "perf_ui.h"

#include <algorithm>
#include <cassert>
#include <utility>

#include "aim/common/imgui_ext.h"
#include "aim/common/util.h"
#include "aim/core/perf.h"
#include "imgui.h"

namespace aim {
namespace {

void DumpFrameTimeline(const FrameTimes& t) {
  std::vector<std::pair<i64, std::string>> time_points;
  auto push_time_span = [&](const TimeSpan& span, const std::string& label) {
    time_points.push_back({span.start, label + "开始"});
    time_points.push_back({span.end, label + "结束"});
  };

  time_points.emplace_back(t.events_start, "开始处理事件");
  time_points.emplace_back(t.update_start, "开始更新状态");
  time_points.emplace_back(t.render.start, "开始渲染");
  push_time_span(t.start_render, "渲染准备");
  push_time_span(t.build_draw_data, "构建绘制数据");
  push_time_span(t.pack_instance_data, "打包实例数据");
  push_time_span(t.upload_instance_data, "上传实例数据");
  push_time_span(t.upload_instance_data_copy_pass, "复制阶段");
  push_time_span(t.upload_instance_data_memcpy, "内存复制");
  push_time_span(t.render_draw_data, "绘制");
  push_time_span(t.finish_render, "渲染收尾");

  time_points.emplace_back(t.begin_render_pass, "开始渲染阶段");
  time_points.emplace_back(t.end_render_pass, "结束渲染阶段");
  time_points.emplace_back(t.imgui_begin_render_pass, "开始界面渲染阶段");
  time_points.emplace_back(t.imgui_end_render_pass, "结束界面渲染阶段");
  time_points.emplace_back(t.imgui_render_draw_data, "绘制界面");
  time_points.emplace_back(t.imgui_prepare_draw_data, "准备界面绘制数据");
  time_points.emplace_back(t.finish_render_submit_command_buffer, "提交渲染命令缓冲区");
  time_points.emplace_back(t.draw_crosshair, "绘制准星");
  time_points.emplace_back(t.acquire_swapchain, "获取交换链");
  time_points.emplace_back(t.submit_swapchain_command_buffer, "提交交换链命令缓冲区");

  std::erase_if(time_points, [](const auto& p) { return p.first <= 0; });
  std::stable_sort(time_points.begin(), time_points.end());

  if (time_points.empty()) {
    return;
  }

  i64 last_time = time_points[0].first;
  std::string last_label = time_points[0].second;
  for (int i = 1; i < time_points.size(); ++i) {
    i64 time = time_points[i].first;
    const std::string& label = time_points[i].second;

    i64 duration_micros = time - last_time;

    ImGui::TextFmt("{:.2f} 毫秒：{} → {}", duration_micros / 1000.0f, last_label, label);
    last_time = time;
    last_label = label;
  }
}

}  // namespace

void DrawPerformanceStats(const RunPerformanceStats& stats) {
  auto& worst_times = stats.worst_times;
  ImGui::AlignTextToFramePadding();
  ImGui::Text("最慢帧");
  ImGui::SameLine();
  ImGui::InfoMarker(std::format("第 {:.1f} 秒，第 {:L} 帧",
                                stats.worst_times_micros / 1000000.0f,
                                worst_times.frame_number));

  float total_ms = (worst_times.end - worst_times.start) / 1000.0;
  ImGui::Indent();
  ImGui::AlignTextToFramePadding();
  ImGui::Text("估算帧率");
  ImGui::SameLine();
  ImGui::Button(MaybeIntToString(1000 / total_ms));
  ImGui::HelpTooltip("假设每帧都这么慢时的帧率。");
  ImGui::TextFmt("总耗时：{:.2f} 毫秒", total_ms);
  ImGui::TextFmt("事件处理：{:.2f} 毫秒",
                 (worst_times.events_end - worst_times.events_start) / 1000.0);
  ImGui::TextFmt("事件数：{}（鼠标事件 {}，最多 {}）",
                 worst_times.events_count,
                 worst_times.mouse_events_count,
                 stats.top_events_count);
  ImGui::TextFmt("更新耗时：{:.2f} 毫秒",
                 (worst_times.update_end - worst_times.update_start) / 1000.0);
  if (worst_times.failed_acquire_swapchain_count > 0) {
    ImGui::TextFmt("获取交换链失败：{:L} 次", worst_times.failed_acquire_swapchain_count);
  }
  if (worst_times.failed_acquire_command_buffer_count > 0) {
    ImGui::TextFmt("获取命令缓冲区失败：{:L} 次",
                   worst_times.failed_acquire_command_buffer_count);
  }
  if (worst_times.render.start > 0) {
    ImGui::TextFmt("渲染耗时：{:.2f} 毫秒", worst_times.render.GetSeconds() * 1000.0);
    ImGui::Indent();
    ImGui::TextFmt("构建绘制数据：{:.2f} 毫秒", worst_times.build_draw_data.GetSeconds() * 1000.0);
    ImGui::TextFmt("打包实例数据：{:.2f} 毫秒",
                   worst_times.pack_instance_data.GetSeconds() * 1000.0);
    ImGui::TextFmt("上传实例数据：{:.2f} 毫秒",
                   worst_times.upload_instance_data.GetSeconds() * 1000.0);
    ImGui::TextFmt("上传实例数据（复制阶段）：{:.2f} 毫秒",
                   worst_times.upload_instance_data_copy_pass.GetSeconds() * 1000.0);
    ImGui::TextFmt("上传实例数据（内存复制）：{:.2f} 毫秒",
                   worst_times.upload_instance_data_memcpy.GetSeconds() * 1000.0);
    ImGui::TextFmt("渲染绘制数据：{:.2f} 毫秒",
                   worst_times.render_draw_data.GetSeconds() * 1000.0);
    ImGui::TextFmt("开始渲染：{:.2f} 毫秒", worst_times.start_render.GetSeconds() * 1000.0);
    ImGui::TextFmt("结束渲染：{:.2f} 毫秒", worst_times.finish_render.GetSeconds() * 1000.0);
    ImGui::Unindent();
  }
  ImGui::Unindent();

  if (ImGui::TreeNode("帧时间线")) {
    DumpFrameTimeline(worst_times);
    ImGui::TreePop();
  }

  ImGui::SpacedSeparator();

  if (stats.failed_acquire_swapchain_count > 0) {
    ImGui::TextFmt("获取交换链失败：{:L} 次", stats.failed_acquire_swapchain_count);
    ImGui::SpacedSeparator();
  }
  if (stats.failed_acquire_command_buffer_count > 0) {
    ImGui::TextFmt("获取命令缓冲区失败：{:L} 次",
                   stats.failed_acquire_command_buffer_count);
    ImGui::SpacedSeparator();
  }

  ImGui::Text("总耗时（毫秒）");
  ImGui::Indent();
  DumpHistogram(stats.total_time_histogram);
  ImGui::Unindent();

  ImGui::SpacedSeparator();
  ImGui::Text("渲染耗时（毫秒）");
  ImGui::Indent();
  DumpHistogram(stats.render_time_histogram);
  ImGui::Unindent();

  ImGui::SpacedSeparator();
  ImGui::Text("更新耗时（毫秒）");
  ImGui::Indent();
  DumpHistogram(stats.update_time_histogram);
  ImGui::Unindent();

  ImGui::SpacedSeparator();
  ImGui::Text("事件耗时（毫秒）");
  ImGui::Indent();
  DumpHistogram(stats.events_time_histogram);
  ImGui::Unindent();
}

}  // namespace aim
