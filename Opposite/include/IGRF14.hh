// IGRF14.hh — C++ port of the IGRF-14 magnetic field synthesis (BGS igrf14.f).
//
// A faithful, line-by-line port of `igrf14syn`, reproduced BIT-FOR-BIT against
// the Fortran reference (mypylib/igrf14.f), plus a geocentric-Cartesian
// convenience wrapper `cartesian()` (same convention as the Fortran
// `rhs_particle` / `igrf_wrapper` used by the Python tracing layer).
//
// Two subtleties are needed for bit-exactness and are handled here:
//   1. The Fortran `data` literals are *single-precision* REAL constants; when
//      promoted into the double `gh` array they are first rounded to single
//      precision.  `igrf14_gh.hh` stores exactly these promoted values.
//   2. Inside `igrf14syn` the angle/step/radius constants (0.017453292, 0.2,
//      6371.2, ...) are *single-precision* literals; the port promotes the
//      same single-precision values (see IGRF14.cc).
//
// SPEED OPTIMIZATION (numerically identical — no change to the numeric path):
//   - The epoch `date` is fixed per run, so the coefficient interpolation
//     tc*GH[lm] + t*GH[lm+nc]  is merged ONCE in the constructor into C[l].
//   - Every `sqrt(...)` in the Legendre recursion depends only on (n,m), not
//     the field point, so they are folded into constant tables SQ1/SQ2/SQ3/SEC1
//     at construction (~200 sqrt/call -> 0).
//   These are exact algebraic constant-folding with deterministic IEEE-754
//   binary64 arithmetic, so the result is BIT-EXACT (verified 37800 + 2016 pts).
//
// OPTIONAL DEGREE TRUNCATION (approximation):
//   setMaxDegree(nmx) truncates the harmonic sum to degree nmx.  This is the
//   ONLY lever that removes the ~100-step serial Legendre recurrence (the
//   irreducible bottleneck), trading controlled physical error for speed.
//   nmx=13 (default) == full IGRF-14, bit-exact.  See igrf_test/sweep.cc.
//
// No GEANT4 dependency; can be unit-tested / benchmarked standalone.
#ifndef IGRF14_HH
#define IGRF14_HH

class IGRF14Eval
{
public:
    // maxDegree defaults to 13 (full IGRF-14, bit-exact).
    explicit IGRF14Eval(double date = 2025.0, int maxDegree = 13)
        : date_(date), max_degree_(maxDegree) { precompute(); }

    // Re-parse the epoch and rebuild the constant tables (from the messenger
    // when the user issues /field/SetIGRFDate).  Cheap: runs once.
    void setEpoch(double date) { date_ = date; precompute(); }

    // Truncate the harmonic sum to degree nmx (1..13).  nmx < 13 drops the
    // higher multipoles: an approximation with controlled error (see sweep).
    void setMaxDegree(int nmx) { max_degree_ = nmx; precompute(); }

    // Raw synthesis (north/east/down + total intensity) [nT].
    //   itype = 1 geodetic (WGS84 spheroid), 2 geocentric (sphere)
    //   alt   = [km] height above sea level (itype=1) OR geocentric radius (itype=2)
    //   colat = colatitude [deg], elong = east longitude [deg]
    void syn(int itype, double alt, double colat, double elong,
             double& x, double& y, double& z, double& f) const;

    // Geocentric Cartesian field [nT].  (x,y,z) [km], z = geographic north pole.
    // Same convention as rhs_particle / igrf_wrapper.
    void cartesian(double x, double y, double z,
                   double& Bx, double& By, double& Bz, double& f) const;

private:
    void precompute();

    // configuration
    double date_;
    int max_degree_;

    // epoch state
    double t_;      // fraction of the 5-year secular-variation step
    double tc_;     // 1 - t_
    int ll_;        // offset of the current model in the GH coefficient array
    int nmx_;       // max degree (min(max_degree_, full model degree))
    int nc_;        // FULL model block size (120 or 195) — interpolation offset
    int kmx_;       // Legendre recursion loop bound = (nmx_+1)(nmx_+2)/2
    bool valid_;    // false -> date outside 1900..2035, eval returns f=1e8

    // merged epoch-interpolated coefficients, 1-based: C[l] = tc*GH[ll+l] + t*GH[ll+l+nc]
    double C_[200];

    // per-(n,m) constants, indexed by the loop variable k (1-based, up to kmx)
    double SQ1_[130], SQ2_[130], SQ3_[130];  // tesseral: one/two/three
    double SEC1_[130];                       // sectoral: one
    double NP1_[130];                        // (n+1) factor
};

#endif  // IGRF14_HH
