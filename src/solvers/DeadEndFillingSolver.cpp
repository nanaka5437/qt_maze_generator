#include "solvers/DeadEndFillingSolver.h"

#include "MazeGrid.h"

int DeadEndFillingSolver::openDegree(const MazeGrid &grid, const QPoint &p) const
{
    int degree = 0;
    for (const QPoint &n : grid.walkableNeighbors(p)) {
        if (!m_filled[n.y()][n.x()]) {
            ++degree;
        }
    }
    return degree;
}

bool DeadEndFillingSolver::isFillable(const MazeGrid &grid, const QPoint &p) const
{
    if (grid.isWall(p) || m_filled[p.y()][p.x()]) {
        return false;
    }
    // Filling either endpoint would erase the very route being looked for.
    if (p == m_start || p == m_end) {
        return false;
    }
    return openDegree(grid, p) <= 1;
}

void DeadEndFillingSolver::init(MazeGrid &grid, const QPoint &start, const QPoint &end)
{
    beginSearch(grid, start, end);

    m_filled.assign(grid.height(), std::vector<bool>(grid.width(), false));
    m_pending.clear();
    m_finished = false;

    for (int y = 0; y < grid.height(); ++y) {
        for (int x = 0; x < grid.width(); ++x) {
            const QPoint p(x, y);
            if (isFillable(grid, p)) {
                m_pending.push_back(p);
            }
        }
    }
}

bool DeadEndFillingSolver::step(MazeGrid &grid)
{
    if (m_finished) {
        return false;
    }

    if (!m_pending.empty()) {
        const QPoint curr = m_pending.front();
        m_pending.pop_front();

        // The queue holds candidates, not certainties: a cell may have been
        // filled already, or may have gained a neighbour since being queued.
        if (!isFillable(grid, curr)) {
            return true;
        }

        m_filled[curr.y()][curr.x()] = true;
        grid[curr.y()][curr.x()].isVisited = true;

        // Plugging a dead end can turn its one neighbour into the next one.
        for (const QPoint &next : grid.walkableNeighbors(curr)) {
            if (isFillable(grid, next)) {
                m_pending.push_back(next);
            }
        }
        return true;
    }

    // Nothing left to plug.
    traceRoute(grid);
    m_finished = true;
    return false;
}

void DeadEndFillingSolver::traceRoute(MazeGrid &grid)
{
    std::vector<std::vector<bool>> seen(grid.height(), std::vector<bool>(grid.width(), false));
    std::deque<QPoint> queue;
    queue.push_back(m_start);
    seen[m_start.y()][m_start.x()] = true;

    while (!queue.empty()) {
        const QPoint curr = queue.front();
        queue.pop_front();

        if (curr == m_end) {
            setPathLength(paintChain(grid, m_parent, m_end));
            return;
        }

        for (const QPoint &next : grid.walkableNeighbors(curr)) {
            if (m_filled[next.y()][next.x()] || seen[next.y()][next.x()]) {
                continue;
            }
            seen[next.y()][next.x()] = true;
            m_parent[next.y()][next.x()] = curr;
            queue.push_back(next);
        }
    }
}
