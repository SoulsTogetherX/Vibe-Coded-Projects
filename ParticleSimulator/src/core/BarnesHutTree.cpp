#include "core/BarnesHutTree.hpp"

#include <algorithm>
#include <numeric>

namespace ps {

int BarnesHutTree::build_recursive(int lo, int hi, float minx, float maxx,
                                   float miny, float maxy, int depth,
                                   const float* px, const float* py,
                                   int leafCap, int maxDepth) {
    // Reserve this node's slot first so children (created during recursion) get
    // strictly larger indices -- relied on by the reverse-order COM pass.
    const int idx = static_cast<int>(nodes_.size());
    nodes_.emplace_back();
    const float cx = 0.5f * (minx + maxx);
    const float cy = 0.5f * (miny + maxy);
    const float hw = 0.5f * (maxx - minx);
    const float hh = 0.5f * (maxy - miny);
    const int count = hi - lo;

    if (count <= leafCap || depth >= maxDepth) {
        Node& nd = nodes_[static_cast<std::size_t>(idx)];
        nd.cx = cx; nd.cy = cy; nd.hw = hw; nd.hh = hh;
        nd.leaf = true;
        nd.start = lo;
        nd.count = count;
        return idx;
    }

    // Stable 4-way partition of order_[lo,hi) by quadrant around (cx, cy).
    // quad = (x >= cx) + 2*(y >= cy).
    int cnt4[4] = {0, 0, 0, 0};
    for (int k = lo; k < hi; ++k) {
        const int p = order_[k];
        const int q = (px[p] >= cx ? 1 : 0) + (py[p] >= cy ? 2 : 0);
        ++cnt4[q];
    }
    int off[4];
    off[0] = lo;
    off[1] = off[0] + cnt4[0];
    off[2] = off[1] + cnt4[1];
    off[3] = off[2] + cnt4[2];
    int cursor[4] = {off[0], off[1], off[2], off[3]};
    scratch_.assign(order_.begin() + lo, order_.begin() + hi);
    for (int t : scratch_) {
        const int q = (px[t] >= cx ? 1 : 0) + (py[t] >= cy ? 2 : 0);
        order_[cursor[q]++] = t;
    }

    // Child bounding boxes.
    const float bx[3] = {minx, cx, maxx};
    const float by[3] = {miny, cy, maxy};
    int children[4];
    for (int q = 0; q < 4; ++q) {
        const int clo = off[q];
        const int chi = off[q] + cnt4[q];
        if (chi == clo) { children[q] = -1; continue; }
        const int col = q & 1;         // 0 -> left, 1 -> right
        const int rowq = (q >> 1) & 1;  // 0 -> top, 1 -> bottom
        children[q] = build_recursive(clo, chi, bx[col], bx[col + 1],
                                      by[rowq], by[rowq + 1], depth + 1,
                                      px, py, leafCap, maxDepth);
    }

    Node& nd = nodes_[static_cast<std::size_t>(idx)];
    nd.cx = cx; nd.cy = cy; nd.hw = hw; nd.hh = hh;
    nd.leaf = false;
    for (int q = 0; q < 4; ++q) nd.child[q] = children[q];
    return idx;
}

void BarnesHutTree::build(const float* px, const float* py,
                          const std::int32_t* type, int n, int numTypes,
                          float worldW, float worldH, int leafCapacity,
                          int maxDepth) {
    T_ = std::max(1, numTypes);
    nodes_.clear();
    order_.resize(n);
    if (n == 0) return;
    std::iota(order_.begin(), order_.end(), 0);

    // Root spans a square that covers the world so quadrant splits stay square-
    // ish; using the world rectangle directly is fine too.
    build_recursive(0, n, 0.0f, worldW, 0.0f, worldH, 0, px, py, leafCapacity, maxDepth);

    // Bottom-up per-type centre-of-mass. Children always have a larger node
    // index than their parent, so a reverse sweep visits children first.
    const std::size_t total = nodes_.size() * static_cast<std::size_t>(T_);
    comX_.assign(total, 0.0f);
    comY_.assign(total, 0.0f);
    cnt_.assign(total, 0);
    for (int idx = static_cast<int>(nodes_.size()) - 1; idx >= 0; --idx) {
        const Node& nd = nodes_[static_cast<std::size_t>(idx)];
        const int base = idx * T_;
        if (nd.leaf) {
            const int end = nd.start + nd.count;
            for (int k = nd.start; k < end; ++k) {
                const int p = order_[k];
                int t = type[p];
                if (t < 0 || t >= T_) t = 0;
                comX_[static_cast<std::size_t>(base + t)] += px[p];
                comY_[static_cast<std::size_t>(base + t)] += py[p];
                cnt_[static_cast<std::size_t>(base + t)] += 1;
            }
        } else {
            for (int c = 0; c < 4; ++c) {
                const int ch = nd.child[c];
                if (ch < 0) continue;
                const int cbase = ch * T_;
                for (int t = 0; t < T_; ++t) {
                    comX_[static_cast<std::size_t>(base + t)] += comX_[static_cast<std::size_t>(cbase + t)];
                    comY_[static_cast<std::size_t>(base + t)] += comY_[static_cast<std::size_t>(cbase + t)];
                    cnt_[static_cast<std::size_t>(base + t)] += cnt_[static_cast<std::size_t>(cbase + t)];
                }
            }
        }
    }
}

} // namespace ps
