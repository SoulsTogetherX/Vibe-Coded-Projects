#pragma once

#include <cstdint>
#include <vector>

namespace ps {

// A Barnes-Hut quadtree specialised for finite-range, per-type interaction
// forces (the particle-life model). Each node stores, per particle type, the
// centre of mass and count of the particles of that type it contains, so a
// distant cluster can be summarised as one weighted point per type.
//
// A query walks the tree with two rules:
//   * Range pruning: if the whole node lies beyond the query's interaction
//     radius, the entire subtree is skipped (this is what keeps it near O(n)).
//   * Opening criterion: if the node is small relative to its distance
//     (size/dist < theta) it is approximated by its per-type aggregates;
//     otherwise the query recurses into the four children. Leaves are always
//     evaluated exactly.
//
// The tree is built single-threaded and traversed read-only, so a full step
// stays deterministic and independent of thread count. Distances are computed
// with minimal-image wrapping when the world wraps, so seam interactions are
// handled (approximately) rather than dropped.
class BarnesHutTree {
public:
    // Build over parallel position/type arrays (indices 0..n-1).
    void build(const float* px, const float* py, const std::int32_t* type,
               int n, int numTypes, float worldW, float worldH,
               int leafCapacity = 16, int maxDepth = 24);

    bool empty() const { return nodes_.empty(); }

    // Traverse for a query point. `maxRadius` is the query's largest possible
    // interaction radius (used for range pruning). `theta` is the opening
    // angle (0 = fully exact, larger = more approximation/faster).
    //   exactFn(int particleIndex)              -- called for each leaf particle
    //   aggFn(float cx, float cy, int type, int count) -- for approximated nodes
    template <class ExactFn, class AggFn>
    void query(float qx, float qy, float theta, float maxRadius,
               bool wrap, float worldW, float worldH,
               ExactFn&& exactFn, AggFn&& aggFn) const {
        if (nodes_.empty()) return;
        const float maxR2 = maxRadius * maxRadius;
        const float theta2 = theta * theta;
        const float halfW = worldW * 0.5f, halfH = worldH * 0.5f;

        int stack[128];
        int sp = 0;
        stack[sp++] = 0;  // root
        while (sp > 0) {
            const int ni = stack[--sp];
            const Node& nd = nodes_[static_cast<std::size_t>(ni)];

            // Minimal-image displacement from query to node centre.
            float ddx = nd.cx - qx;
            float ddy = nd.cy - qy;
            if (wrap) {
                if (ddx >  halfW) ddx -= worldW; else if (ddx < -halfW) ddx += worldW;
                if (ddy >  halfH) ddy -= worldH; else if (ddy < -halfH) ddy += worldH;
            }

            // Range prune: nearest point of the node's box beyond maxRadius?
            float gx = (ddx < 0 ? -ddx : ddx) - nd.hw; if (gx < 0) gx = 0;
            float gy = (ddy < 0 ? -ddy : ddy) - nd.hh; if (gy < 0) gy = 0;
            if (gx * gx + gy * gy >= maxR2) continue;

            if (nd.leaf) {
                const int end = nd.start + nd.count;
                for (int k = nd.start; k < end; ++k) exactFn(order_[k]);
                continue;
            }

            // Opening criterion: node width small vs distance -> approximate.
            const float d2 = ddx * ddx + ddy * ddy;
            const float s = 2.0f * (nd.hw > nd.hh ? nd.hw : nd.hh);
            if (s * s < theta2 * d2) {
                const int base = ni * T_;
                for (int t = 0; t < T_; ++t) {
                    const int c = cnt_[static_cast<std::size_t>(base + t)];
                    if (c > 0) {
                        const float inv = 1.0f / static_cast<float>(c);
                        aggFn(comX_[static_cast<std::size_t>(base + t)] * inv,
                              comY_[static_cast<std::size_t>(base + t)] * inv, t, c);
                    }
                }
            } else {
                for (int c = 0; c < 4; ++c)
                    if (nd.child[c] >= 0) stack[sp++] = nd.child[c];
            }
        }
    }

    int node_count() const { return static_cast<int>(nodes_.size()); }

private:
    struct Node {
        float cx = 0, cy = 0;    // centre of the node's region
        float hw = 0, hh = 0;    // half-width / half-height of the region
        int child[4] = {-1, -1, -1, -1};
        int start = 0, count = 0;  // particle range in order_ (leaves)
        bool leaf = true;
    };

    int build_recursive(int lo, int hi, float minx, float maxx,
                        float miny, float maxy, int depth,
                        const float* px, const float* py, int leafCap, int maxDepth);

    std::vector<Node> nodes_;
    std::vector<int> order_;        // particle indices grouped by leaf
    std::vector<int> scratch_;      // partition scratch
    std::vector<float> comX_, comY_;  // per node*T_ centre-of-mass sums
    std::vector<int> cnt_;            // per node*T_ counts
    int T_ = 0;
};

} // namespace ps
