// 计算GPU执行某段指令耗时
// 相关notes: learning-notes

#pragma once

#include <glad/gl.h>

#include <array>
#include <cstddef>
#include <cstdint>

class GpuProfiler final {
public:
    GpuProfiler();
    ~GpuProfiler();

    GpuProfiler(const GpuProfiler&) = delete;
    GpuProfiler& operator=(const GpuProfiler&) = delete;

    GpuProfiler(GpuProfiler&& other) noexcept;
    GpuProfiler& operator=(GpuProfiler&& other) noexcept;

    // 所有函数全部设置为noexcept, 即不接受这些函数返回的异常
    // 因为性能分析工具不应影响主循环

    // begin measure, 向GPU下发测量命令, 不等待
    void beginFrame() noexcept;

    // end, 同样是测量命令
    void endFrame() noexcept;

    // 检查历史提交的query是否已完成, 不等待gpu
    void poll() noexcept;

    [[nodiscard]] bool hasResult() const noexcept {
        return hasResult_;
    }

    [[nodiscard]] double latestGpuTimeMs() const noexcept {
        return latestGpuTimeMs_;
    }

private:
    static constexpr std::size_t QUERY_COUNT = 4;

    // 环形 buffer pool
    std::array<GLuint, QUERY_COUNT> queries_{}; // 存放申请的四个query句柄
    std::array<bool, QUERY_COUNT> pending_{};   // 标记对应query是否已经提交给gpu
   
    // 极端情况下, query中可能存在倒序数字, 通过比较querySequence_[i] > last_seq 可以保证顺序不出错
    std::array<std::uint64_t, QUERY_COUNT> querySequence_{};
    std::uint64_t nextSequence_ = 0;    // 全局seq编号, 严格递增
    std::uint64_t latestSequence_ = 0;

    // 索引游标, 控制当前操作位置
    std::size_t nextQuery_ = 0; // 写入缓冲的下标位置
    int activeQuery_ = -1;      // 当前帧在录制的槽位索引

    double latestGpuTimeMs_ = 0.0;
    bool hasResult_ = false;    // 是否成功被写入

    void release() noexcept;    // 释放资源

};