#include "GpuProfiler.hpp"

#include <stdexcept>
#include <utility>

GpuProfiler::GpuProfiler() {
    glCreateQueries(
        GL_TIME_ELAPSED,
        static_cast<GLsizei>(QUERY_COUNT),
        queries_.data()
    );

    for (const GLuint query: queries_) {
        if (query == 0) {
            release();
            throw std::runtime_error (
                 "Failed to create GPU timer queries."
            );
        }
    }
}

GpuProfiler::~GpuProfiler() {
    release();
}

// move semantics

GpuProfiler::GpuProfiler(GpuProfiler&& other) noexcept
    : queries_(std::exchange(
          other.queries_,
          std::array<GLuint, QUERY_COUNT>{}
      )),
      pending_(std::exchange(
          other.pending_,
          std::array<bool, QUERY_COUNT>{}
      )),
      querySequence_(std::exchange(
          other.querySequence_,
          std::array<std::uint64_t, QUERY_COUNT>{}
      )),
      nextQuery_(std::exchange(other.nextQuery_, 0)),
      activeQuery_(std::exchange(other.activeQuery_, -1)),
      nextSequence_(std::exchange(other.nextSequence_, 0)),
      latestSequence_(std::exchange(other.latestSequence_, 0)),
      latestGpuTimeMs_(std::exchange(other.latestGpuTimeMs_, 0.0)),
      hasResult_(std::exchange(other.hasResult_, false)) {}

GpuProfiler& GpuProfiler::operator=(GpuProfiler&& other) noexcept {
    if (this != &other) {
        release();

        queries_ = std::exchange(
            other.queries_,
            std::array<GLuint, QUERY_COUNT>{}
        );

        pending_ = std::exchange(
            other.pending_,
            std::array<bool, QUERY_COUNT>{}
        );

        querySequence_ = std::exchange(
            other.querySequence_,
            std::array<std::uint64_t, QUERY_COUNT>{}
        );

        nextQuery_ = std::exchange(other.nextQuery_, 0);
        activeQuery_ = std::exchange(other.activeQuery_, -1);

        nextSequence_ = std::exchange(other.nextSequence_, 0);
        latestSequence_ = std::exchange(other.latestSequence_, 0);

        latestGpuTimeMs_ = std::exchange(
            other.latestGpuTimeMs_, 0.0
        );

        hasResult_ = std::exchange(other.hasResult_, false);
    }

    return *this;
}

void GpuProfiler::beginFrame() noexcept {
    if (activeQuery_ >= 0) {
        return ;
    }

    // 回收已经完成的query
    poll();

    for (std::size_t offset = 0; offset < QUERY_COUNT; ++offset) {
        const std::size_t index = (nextQuery_ + offset) % QUERY_COUNT;

        if (pending_[index] || (queries_[index] == 0)) {
            continue;
        }

        glBeginQuery(GL_TIME_ELAPSED, queries_[index]);

        activeQuery_ = static_cast<int>(index);
        querySequence_[index] = ++nextSequence_;

        nextQuery_ = (index + 1) % QUERY_COUNT;

        // 只允许查询一个有效的
        return ;
    }
}

void GpuProfiler::endFrame() noexcept {
    if (activeQuery_ < 0) {
        return;
    }

    const std::size_t index =
        static_cast<std::size_t>(activeQuery_);

    glEndQuery(GL_TIME_ELAPSED);

    pending_[index] = true;
    activeQuery_ = -1;  // 重新赋值, 返回无激活状态
}

void GpuProfiler::poll() noexcept {
    for (std::size_t i = 0; i < QUERY_COUNT; ++i) {
        if (!pending_[i]) {
            continue;
        }

        GLint available = GL_FALSE;

        glGetQueryObjectiv(
            queries_[i],
            GL_QUERY_RESULT_AVAILABLE,
            &available
        );

        if (available != GL_TRUE) {
            continue;
        }

        GLuint64 elapsedNanoseconds = 0;

        glGetQueryObjectui64v(
            queries_[i],
            GL_QUERY_RESULT,
            &elapsedNanoseconds
        );

        // 防止较旧的结果覆盖较新的结果
        if (querySequence_[i] > latestSequence_) {
            latestSequence_ = querySequence_[i];

            latestGpuTimeMs_ =
                static_cast<double>(elapsedNanoseconds)
                / 1'000'000.0;

            hasResult_ = true;
        }

        pending_[i] = false;    // 查询结束状态回退

    }
}

void GpuProfiler::release() noexcept {
    // 如果对象销毁时仍有活动 Query，先结束它
    if (activeQuery_ >= 0) {
        glEndQuery(GL_TIME_ELAPSED);
        activeQuery_ = -1;
    }

    for (GLuint& query : queries_) {
        if (query != 0) {
            glDeleteQueries(1, &query);
            query = 0;
        }
    }

    pending_.fill(false);
    querySequence_.fill(0);

    nextQuery_ = 0;
    nextSequence_ = 0;
    latestSequence_ = 0;

    latestGpuTimeMs_ = 0.0;
    hasResult_ = false;
}