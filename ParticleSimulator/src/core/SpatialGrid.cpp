#include "core/SpatialGrid.hpp"

#include <algorithm>
#include <cmath>

namespace ps {

void SpatialGrid::configure(float width, float height, float cellSize, bool wrap) {
    width_ = width;
    height_ = height;
    cell_size_ = (cellSize > 1e-6f) ? cellSize : 1.0f;
    wrap_ = wrap;
    cols_ = std::max(1, static_cast<int>(std::ceil(width_ / cell_size_)));
    rows_ = std::max(1, static_cast<int>(std::ceil(height_ / cell_size_)));
}

int SpatialGrid::cell_col(float x) const {
    int c = static_cast<int>(std::floor(x / cell_size_));
    if (c < 0) c = 0;
    if (c >= cols_) c = cols_ - 1;
    return c;
}

int SpatialGrid::cell_row(float y) const {
    int r = static_cast<int>(std::floor(y / cell_size_));
    if (r < 0) r = 0;
    if (r >= rows_) r = rows_ - 1;
    return r;
}

void SpatialGrid::build(const std::vector<float>& posX,
                        const std::vector<float>& posY) {
    const int n = static_cast<int>(posX.size());
    const int numCells = cols_ * rows_;

    counts_.assign(numCells, 0);
    cell_start_.assign(numCells + 1, 0);
    sorted_.resize(n);

    // Pass 1: count particles per cell.
    for (int i = 0; i < n; ++i) {
        const int cell = cell_row(posY[i]) * cols_ + cell_col(posX[i]);
        ++counts_[cell];
    }

    // Pass 2: prefix sum -> CSR start offsets.
    int running = 0;
    for (int c = 0; c < numCells; ++c) {
        cell_start_[c] = running;
        running += counts_[c];
    }
    cell_start_[numCells] = running;

    // Pass 3: scatter particle indices into their cell buckets. We reuse
    // counts_ as a per-cell write cursor; iterating i in ascending order keeps
    // indices within a cell sorted, which makes force summation deterministic.
    for (int c = 0; c < numCells; ++c) counts_[c] = cell_start_[c];
    for (int i = 0; i < n; ++i) {
        const int cell = cell_row(posY[i]) * cols_ + cell_col(posX[i]);
        sorted_[counts_[cell]++] = i;
    }
}

} // namespace ps
