#pragma once

#include <vector>

namespace ps {

// Uniform spatial hash grid stored in CSR form (cell_start_ + sorted_) so that
// neighbour queries touch contiguous memory. Rebuilt every frame from the
// current particle positions. Cell size should be >= the largest interaction
// radius so a particle only needs to inspect its own cell plus the 8 around it.
class SpatialGrid {
public:
    // Configure the world extent and cell size. `wrap` makes neighbour lookups
    // toroidal (cells wrap across edges) to match a wrapping world boundary.
    void configure(float width, float height, float cellSize, bool wrap);

    int cols() const { return cols_; }
    int rows() const { return rows_; }
    float cell_size() const { return cell_size_; }
    bool wrap() const { return wrap_; }

    // Rebuild the grid from N particle positions (parallel arrays).
    void build(const std::vector<float>& posX, const std::vector<float>& posY);

    // Invoke fn(neighbourIndex) for every particle whose cell is within the
    // 3x3 block around world position (x, y). The particle itself is included
    // if it lives in the grid, so callers must skip self-comparison.
    template <class Fn>
    void for_neighbors(float x, float y, Fn&& fn) const {
        if (cols_ == 0 || rows_ == 0) return;
        const int c0 = cell_col(x);
        const int r0 = cell_row(y);
        for (int dr = -1; dr <= 1; ++dr) {
            for (int dc = -1; dc <= 1; ++dc) {
                int c = c0 + dc;
                int r = r0 + dr;
                if (wrap_) {
                    c = wrap_index(c, cols_);
                    r = wrap_index(r, rows_);
                } else {
                    if (c < 0 || c >= cols_ || r < 0 || r >= rows_) continue;
                }
                const int cell = r * cols_ + c;
                const int start = cell_start_[cell];
                const int end = cell_start_[cell + 1];
                for (int k = start; k < end; ++k) {
                    fn(sorted_[k]);
                }
            }
        }
    }

    // Invokes fn(begin, end) for each of the up-to-9 cells in the 3x3 block
    // around cell (col, row), where [begin, end) is the contiguous index range
    // of that cell within the cell-sorted ordering (see build()/sorted()).
    // This is the fast path used after the particle arrays are reordered into
    // cell order, so the neighbour loop reads sequential memory.
    template <class Fn>
    void for_neighbor_cells(int col, int row, Fn&& fn) const {
        if (cols_ == 0 || rows_ == 0) return;
        for (int dr = -1; dr <= 1; ++dr) {
            for (int dc = -1; dc <= 1; ++dc) {
                int c = col + dc;
                int r = row + dr;
                if (wrap_) {
                    c = wrap_index(c, cols_);
                    r = wrap_index(r, rows_);
                } else {
                    if (c < 0 || c >= cols_ || r < 0 || r >= rows_) continue;
                }
                const int cell = r * cols_ + c;
                fn(cell_start_[cell], cell_start_[cell + 1]);
            }
        }
    }

    // Like for_neighbor_cells, but also passes the cell's linear index so the
    // caller can look up per-cell data (e.g. force aggregates). fn signature:
    // fn(int cellIndex, int begin, int end).
    template <class Fn>
    void for_neighbor_cells_indexed(int col, int row, Fn&& fn) const {
        if (cols_ == 0 || rows_ == 0) return;
        for (int dr = -1; dr <= 1; ++dr) {
            for (int dc = -1; dc <= 1; ++dc) {
                int c = col + dc;
                int r = row + dr;
                if (wrap_) {
                    c = wrap_index(c, cols_);
                    r = wrap_index(r, rows_);
                } else {
                    if (c < 0 || c >= cols_ || r < 0 || r >= rows_) continue;
                }
                const int cell = r * cols_ + c;
                fn(cell, cell_start_[cell], cell_start_[cell + 1]);
            }
        }
    }

    int cell_index(int col, int row) const { return row * cols_ + col; }
    int num_cells() const { return cols_ * rows_; }

    // Cell-sorted particle order produced by the last build(): sorted()[k] is
    // the original index of the particle occupying slot k. Slots of one cell are
    // contiguous, which is what makes reordering the SoA arrays worthwhile.
    const std::vector<int>& sorted() const { return sorted_; }

    int cell_col(float x) const;
    int cell_row(float y) const;

private:
    static int wrap_index(int v, int n) {
        v %= n;
        if (v < 0) v += n;
        return v;
    }

    float width_ = 0.0f;
    float height_ = 0.0f;
    float cell_size_ = 1.0f;
    bool wrap_ = false;
    int cols_ = 0;
    int rows_ = 0;

    std::vector<int> cell_start_;  // size cols_*rows_ + 1 (CSR offsets)
    std::vector<int> sorted_;      // particle indices grouped by cell
    std::vector<int> counts_;      // scratch reused across builds
};

} // namespace ps
