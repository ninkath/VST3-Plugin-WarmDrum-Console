#pragma once

#include <cmath>

/*  First-order antiderivative anti-aliasing (ADAA) waveshapers, with zero latency.

    Only the *distortion residual* r(x) = f(x) - x goes through ADAA:

        y[n] = x[n] + mix * ( R(x[n]) - R(x[n-1]) ) / ( x[n] - x[n-1] )

    where R is the antiderivative of r. The clean part of the signal passes straight
    through, so there is no half-sample delay and no high-frequency droop on the
    undistorted signal. That keeps the parallel MIX phase-aligned with the dry signal.
    Maths in double precision, since ADAA divides small differences.
*/
namespace adaa
{
    // Numerically safe log(cosh(x))
    inline double logCosh (double x) noexcept
    {
        const double a = std::abs (x);
        return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
    }

    /** Asymmetric triode curve: f(x) = (tanh(k x + b) - tanh b) / (k (1 - tanh^2 b)).
        Unity gain for small signals, rounder on one side -> mostly 2nd harmonic. */
    struct Triode
    {
        double k = 1.0, b = 0.0, tb = 0.0, norm = 1.0;

        void set (double drive, double bias) noexcept
        {
            k = drive; b = bias; tb = std::tanh (b);
            norm = 1.0 / (k * (1.0 - tb * tb));
        }

        double f (double x) const noexcept { return (std::tanh (k * x + b) - tb) * norm; }
        double F (double x) const noexcept { return (logCosh (k * x + b) / k - tb * x) * norm; }   // antiderivative of f
    };

    /** Symmetric tape curve: f(x) = tanh(k x) / k. Mostly 3rd harmonic. */
    struct Tape
    {
        double k = 1.0;

        void set (double drive) noexcept { k = drive; }
        double f (double x) const noexcept { return std::tanh (k * x) / k; }
        double F (double x) const noexcept { return logCosh (k * x) / (k * k); }
    };

    /** Runs the residual of a shaper through first-order ADAA. One instance per channel. */
    template <typename Shaper>
    class ResidualADAA
    {
    public:
        void reset() noexcept { x1 = 0.0; }

        /** Returns the anti-aliased residual f(x) - x for this sample. */
        double process (const Shaper& s, double x) noexcept
        {
            const double dx = x - x1;
            double r;

            if (std::abs (dx) > 1.0e-5)
                r = ((s.F (x) - 0.5 * x * x) - (s.F (x1) - 0.5 * x1 * x1)) / dx;
            else
            {
                const double mid = 0.5 * (x + x1);   // ill-conditioned case: use the midpoint
                r = s.f (mid) - mid;
            }

            x1 = x;
            return r;
        }

    private:
        double x1 = 0.0;
    };
}
