#pragma once

#include "StressBalance.hpp"

#include "libslic3r/GCode/GCodeProcessor.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace Slic3r {
class Print;

namespace Bluewhale {

// BlueWhale: tells the preview which pieces of the outer wall the stress model finds at risk. It only looks at the finished
// G-code; nothing it does reaches the file.
class StressRisk
{
public:
    // A piece of a move: it ends at `end` (0..1 of the move).
    struct Piece
    {
        float end     = 1.f;
        bool  at_risk = false;
    };

    // Returns null where the model does not apply: other filaments than PETG, spiral vase, belt printers, calibrations.
    // `balance` may be null; if it is not, its calculation is used again and its bed temperature counts.
    static std::shared_ptr<StressRisk> create(const Print &print, const StressBalance *balance, double nozzle_temperature, double bed_temperature);

    // The fan the walls really get, known once the G-code is complete.
    void read_fan(const std::vector<GCodeProcessorResult::MoveVertex> &moves);

    // The move from `prev` to `curr`, divided where the risk crosses the limit. One piece if nothing changes on the way.
    std::vector<Piece> pieces(const GCodeProcessorResult::MoveVertex &prev, const GCodeProcessorResult::MoveVertex &curr) const;
    // Share (0..1) of the outer wall's material that is at risk.
    double share_of_outer_wall(const std::vector<GCodeProcessorResult::MoveVertex> &moves) const;

    double limit() const { return m_limits.target; }

private:
    double risk_at(const Vec3f &position) const; // at the reference conditions

    std::vector<StressPart> m_parts; // shifts include the offset of the plate
    StressLimits            m_limits;
    StressSettings          m_settings;
    double                  m_nozzle = 0.; // deg C, for which the parts were calculated
};

} // namespace Bluewhale
} // namespace Slic3r
