#include "StressCalibration.hpp"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace Slic3r { namespace Bluewhale {

namespace {

// Calculated behaviour of the test parts, see bluewhale/modell/stress_reference.py. Both parts cool differently from a
// large part, so the measured values are compared with these and not with the slopes of the stress formula.
constexpr double STRIP_SLOPE      = 0.90;   // bend per fan^0.7, relative to the bend at 30 % fan, room 24 deg C
constexpr double STRIP_SLOPE_ROOM = 0.019;  // change per deg C of room temperature
constexpr double BOND_FAN         = -0.65;  // ln(load) per fan^0.7
constexpr double BOND_NOZZLE      = 0.0048; // ln(load) per deg C
// The same on the blocks of the formula part, where the bed warms the columns less
constexpr double BOND_FAN_RAISED    = -0.72;
constexpr double BOND_NOZZLE_RAISED = 0.0053;
// Absolute values at 30 % fan: gap below a strip, and breaking load at 240 deg C
constexpr double STRIP_GAP        = 1.45;    // mm, room 24 deg C
constexpr double STRIP_GAP_ROOM   = -0.051;  // mm per deg C of room temperature
constexpr double BOND_LOAD_RAISED = 2150.;   // g
constexpr double MAX_EFFECT       = 4.;
constexpr double ASSUMED_ERROR    = 0.5;     // of the calculated effects

double fan_term(double percent) { return std::pow(std::clamp(percent / 100., 0., 1.), 0.7); }

struct Fit
{
    bool            valid = false;
    Eigen::VectorXd value;
    Eigen::MatrixXd covariance;
};

// Least squares; needs at least one value more than unknowns to tell the scatter.
Fit least_squares(const Eigen::MatrixXd &A, const Eigen::VectorXd &b)
{
    Fit out;
    if (A.rows() <= A.cols())
        return out;
    const Eigen::ColPivHouseholderQR<Eigen::MatrixXd> qr(A);
    if (qr.rank() < A.cols())
        return out;
    out.value      = qr.solve(b);
    out.covariance = (A.transpose() * A).inverse() * ((A * out.value - b).squaredNorm() / double(A.rows() - A.cols()));
    out.valid      = true;
    return out;
}

StressEffect effect(double slope, double error, double reference)
{
    StressEffect out;
    out.effect = std::clamp(slope / reference, 0., MAX_EFFECT);
    out.error  = std::abs(error / reference);
    out.valid  = std::isfinite(slope) && std::isfinite(error);
    return out;
}

} // namespace

int stress_strip(double y)
{
    return std::clamp(int(std::lround((y - STRESS_STRIP_FIRST) / STRESS_STRIP_PITCH)), 0, STRESS_STRIPS - 1);
}

double stress_strip_fan(int strip, double first, double last) { return first + (last - first) * strip / (STRESS_STRIPS - 1); }

int stress_bond_segment(double z)
{
    // A layer that ends on the border belongs to the segment below.
    return std::clamp(int((z - 1e-4) / STRESS_BOND_SEGMENT), 0, STRESS_BOND_SEGMENTS - 1);
}

namespace {

// Unknowns: gap at 30 % fan, change per fan term
Fit fit_strips(double first_fan, double last_fan, const std::vector<double> &gaps)
{
    std::vector<std::array<double, 2>> points;
    for (int i = 0; i < std::min(STRESS_STRIPS, int(gaps.size())); ++i)
        if (gaps[i] > 0.)
            points.push_back({fan_term(stress_strip_fan(i, first_fan, last_fan)), gaps[i]});
    Eigen::MatrixXd A(points.size(), 2);
    Eigen::VectorXd b(points.size());
    // With the fan term counted from 30 %, the first unknown is the bend there.
    for (size_t i = 0; i < points.size(); ++i)
        A(i, 0) = 1., A(i, 1) = points[i][0] - fan_term(30.), b(i) = points[i][1];
    return least_squares(A, b);
}

double limited_room(double room) { return std::clamp(room, 10., 40.) - 24.; }

StressEffect strip_effect(const Fit &fit, double room)
{
    if (!fit.valid || fit.value(0) <= 0.)
        return {};
    return effect(fit.value(1) / fit.value(0), std::sqrt(fit.covariance(1, 1)) / fit.value(0),
                  STRIP_SLOPE + STRIP_SLOPE_ROOM * limited_room(room));
}

// Unknowns: ln(load) at 30 % fan and the temperature of the filament, change per fan term, per deg C and per segment
Fit fit_bond(double fan_low, double fan_high, double nozzle_low, double nozzle_high,
                                      const std::array<std::array<double, STRESS_BOND_COLUMNS>, STRESS_BOND_SEGMENTS> &grams)
{
    std::vector<std::array<double, 4>> points;
    for (int s = 0; s < STRESS_BOND_SEGMENTS; ++s)
        for (double g : grams[s])
            if (g > 0.)
                points.push_back({fan_term(STRESS_BOND_FAN_HIGH[s] ? fan_high : fan_low) - fan_term(30.), STRESS_BOND_NOZZLE_HIGH[s] ? nozzle_high : nozzle_low,
                                  s - 0.5 * (STRESS_BOND_SEGMENTS - 1), std::log(g)});
    Eigen::MatrixXd A(points.size(), 4);
    Eigen::VectorXd b(points.size());
    for (size_t i = 0; i < points.size(); ++i) {
        A.row(i) << 1., points[i][0], points[i][1], points[i][2];
        b(i) = points[i][3];
    }
    return least_squares(A, b);
}

} // namespace

StressEffect evaluate_stress_strips(double first_fan, double last_fan, double room, const std::vector<double> &gaps)
{
    return strip_effect(fit_strips(first_fan, last_fan, gaps), room);
}

StressBondResult evaluate_stress_bond(double fan_low, double fan_high, double nozzle_low, double nozzle_high,
                                      const std::array<std::array<double, STRESS_BOND_COLUMNS>, STRESS_BOND_SEGMENTS> &grams)
{
    StressBondResult out;
    if (const Fit fit = fit_bond(fan_low, fan_high, nozzle_low, nozzle_high, grams); fit.valid) {
        out.fan    = effect(fit.value(1), std::sqrt(fit.covariance(1, 1)), BOND_FAN);
        out.nozzle = effect(fit.value(2), std::sqrt(fit.covariance(2, 2)), BOND_NOZZLE);
    }
    return out;
}

StressFormulaResult evaluate_stress_formula(const StressFormulaRange &range, const std::vector<double> &gaps,
                                            const std::array<std::array<double, STRESS_BOND_COLUMNS>, STRESS_BOND_SEGMENTS> &grams)
{
    StressFormulaResult out;
    const Fit strips = fit_strips(range.fan_first, range.fan_last, gaps);
    const Fit bond   = fit_bond(range.fan_first, range.fan_last, range.nozzle_low, range.nozzle_high, grams);
    out.tension      = strip_effect(strips, range.room);
    if (!out.tension.valid || !bond.valid)
        return out;
    out.fan    = effect(bond.value(1), std::sqrt(bond.covariance(1, 1)), BOND_FAN_RAISED);
    out.nozzle = effect(bond.value(2), std::sqrt(bond.covariance(2, 2)), BOND_NOZZLE_RAISED);
    // Risk = tension / bond. Both are compared with the calculation at the same conditions.
    const double tension = strips.value(0) / (STRIP_GAP + STRIP_GAP_ROOM * limited_room(range.room));
    const double load    = std::exp(bond.value(0)) / (BOND_LOAD_RAISED * std::exp(BOND_NOZZLE_RAISED * (range.nozzle - 240.)));
    const double scale   = tension / load;
    out.risk  = effect(scale, scale * std::sqrt(strips.covariance(0, 0) / (strips.value(0) * strips.value(0)) + bond.covariance(0, 0)), 1.);
    out.valid = out.fan.valid && out.nozzle.valid && out.risk.valid;
    return out;
}

double weighted_effect(const StressEffect &effect)
{
    const double measured = 1. / std::max(1e-6, effect.error * effect.error), assumed = 1. / (ASSUMED_ERROR * ASSUMED_ERROR);
    return (effect.effect * measured + assumed) / (measured + assumed);
}

}} // namespace Slic3r::Bluewhale
