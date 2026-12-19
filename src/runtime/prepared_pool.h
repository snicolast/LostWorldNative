// Only the preparation thread changes the pool. A frame is reusable once
// neither the window nor the ready queue holds it.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

template<class Frame>
std::shared_ptr<Frame> take_prepared(std::vector<std::shared_ptr<Frame>>& pool, uint64_t serial) {
    std::shared_ptr<Frame> next;
    // Keep enough room for the displayed scene and layers, three waiting
    // frames and the one being prepared, even when the queue is quiet.
    constexpr std::size_t warm_frames = 6;
    bool spare = false;
    for (auto it = pool.begin(); it != pool.end(); ++it) {
        if (it->use_count() != 1) continue;
        if (!next) {
            next = *it;
            if (pool.size() <= warm_frames || serial % 8) break;
        } else if (!spare) {
            spare = true;
        } else if (serial - (*it)->serial >= 120) {
            // A stall can grow the pool for just a few frames. Keep a spare
            // and release at most one cold scene every eight preparations.
            pool.erase(it);
            break;
        }
    }
    if (!next) pool.push_back(next = std::make_shared<Frame>());
    return next;
}
