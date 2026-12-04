// IGRF14.cc — IGRF-14 evaluator (see IGRF14.hh).
#include "IGRF14.hh"
#include "igrf14_gh.hh"
#include <cmath>

namespace {

// Same single-precision-promoted constants as IGRF14.cc, so the results are
// bit-identical to the Fortran reference (default REAL literals).
constexpr double kDegToRad  = (double)(float)0.017453292;  // pi/180 (single)
constexpr double kStepYears = (double)(float)0.2;          // 1/5 year step
constexpr double kEarthRef  = (double)(float)6371.2;       // IGRF ref radius [km]
constexpr double kWGS84A2   = (double)(float)40680631.6;   // WGS84 a^2 [km^2]
constexpr double kWGS84B2   = (double)(float)40408296.0;   // WGS84 b^2 [km^2]
constexpr double kRadToDeg  = 180.0 / 3.141592653589793;   // double pi (wrapper)

}  // namespace

void IGRF14Eval::precompute()
{
    valid_ = true;

    int full_nmx;   // degree of the full model for this epoch (10 or 13)
    int full_nc;    // coefficients per full-model block (120 or 195)

    if (date_ >= 2025.0) {
        // ----- Fortran label 1 (isv==0) -----
        t_  = date_ - 2025.0;
        tc_ = 1.0;
        ll_ = 3450;
        full_nmx = 13;
        full_nc  = full_nmx * (full_nmx + 2);      // 195
    } else {
        t_ = kStepYears * (date_ - 1900.0);
        int llt = (int)t_;                         // Fortran: ll = t (truncation)
        double one = (double)llt;
        t_ = t_ - one;
        if (date_ < 1995.0) {
            full_nmx = 10;
            full_nc  = full_nmx * (full_nmx + 2);  // 120
            ll_ = full_nc * llt;
        } else {
            full_nmx = 13;
            full_nc  = full_nmx * (full_nmx + 2);  // 195
            llt = (int)(kStepYears * (date_ - 1995.0));
            ll_ = 120 * 19 + full_nc * llt;
        }
        tc_ = 1.0 - t_;
    }

    if (date_ < 1900.0 || date_ > 2035.0) {
        valid_ = false;                            // igrf14syn returns f=1e8 here
        return;
    }

    // Apply the (optional) degree truncation.  nc_ keeps the FULL block size:
    // the epoch interpolation C[l] = tc*GH[ll+l] + t*GH[ll+l+nc_] must still
    // jump nc_ = full_nc coefficients to reach the secular-variation block,
    // even when we only sum the first nmx_ degrees.
    int maxd = max_degree_;
    if (maxd < 1)  maxd = 1;
    if (maxd > full_nmx) maxd = full_nmx;
    nmx_ = maxd;
    nc_  = full_nc;
    kmx_ = (nmx_ + 1) * (nmx_ + 2) / 2;            // truncated loop bound
    int nc_trunc = nmx_ * (nmx_ + 2);              // truncated coefficient count

    // ---- merge the epoch coefficient interpolation into one array ----
    // C[l] = tc*GH[ll+l] + t*GH[ll+l+nc]  (l = 1 .. nc_trunc; +1 for lm+1 access)
    for (int l = 1; l <= nc_trunc + 1; ++l)
        C_[l] = tc_ * GH[ll_ + l] + t_ * GH[ll_ + l + nc_];

    // ---- fold the (n,m)-dependent recursion constants into tables ----
    // Replay the exact integer (n,m) progression of igrf14syn (k = 2..kmx).
    int n = 0, m = 1;
    for (int k = 2; k <= kmx_; ++k) {
        if (n < m) { m = 0; n = n + 1; }
        double fn = (double)n;
        double fm = (double)m;
        if (m != n) {
            double gmm = (double)(m * m);
            double gn  = (double)(n - 1);
            double one = std::sqrt(fn * fn - gmm);
            double two = std::sqrt(gn * gn - gmm) / one;
            double three = (fn + gn) / one;
            SQ1_[k] = one;
            SQ2_[k] = two;
            SQ3_[k] = three;
        } else if (k != 3) {
            SEC1_[k] = std::sqrt(1.0 - 0.5 / fm);
        }
        NP1_[k] = fn + 1.0;                        // == (fn + 1.0) in synthesis
        m = m + 1;
    }
}

void IGRF14Eval::syn(int itype, double alt, double colat, double elong,
                     double& x, double& y, double& z, double& f) const
{
    x = 0.0;
    y = 0.0;
    z = 0.0;
    if (!valid_) {
        f = 1.0e8;
        return;
    }

    double r   = alt;
    double one = colat * kDegToRad;
    double ct  = std::cos(one);
    double st  = std::sin(one);
    one        = elong * kDegToRad;
    double cl[14], sl[14];
    cl[1] = std::cos(one);
    sl[1] = std::sin(one);
    double cd = 1.0;
    double sd = 0.0;

    if (itype != 2) {
        // conversion from geodetic to geocentric (WGS84 spheroid)
        double a2 = kWGS84A2;
        double b2 = kWGS84B2;
        one        = a2 * st * st;
        double two = b2 * ct * ct;
        double three = one + two;
        double rho = std::sqrt(three);
        r = std::sqrt(alt * (alt + 2.0 * rho) + (a2 * one + b2 * two) / three);
        cd = (alt + rho) / r;
        sd = (a2 - b2) / rho * ct * st / r;
        one = ct;
        ct  = ct * cd - st * sd;
        st  = st * cd + one * sd;
    }

    double ratio = kEarthRef / r;
    double rr    = ratio * ratio;

    double p[106], q[106];
    p[1] = 1.0;
    p[3] = st;
    q[1] = 0.0;
    q[3] = ct;

    int l = 1;
    int m = 1;
    int n = 0;
    double one_, two_, three_;

    for (int k = 2; k <= kmx_; ++k) {
        if (n < m) {
            m  = 0;
            n  = n + 1;
            rr = rr * ratio;
        }
        double fm = (double)m;

        if (m != n) {
            // tesseral harmonic (m < n) — constants precomputed
            one_   = SQ1_[k];
            two_   = SQ2_[k];
            three_ = SQ3_[k];
            int i  = k - n;
            int j  = i - n + 1;
            p[k] = three_ * ct * p[i] - two_ * p[j];
            q[k] = three_ * (ct * q[i] - st * p[i]) - two_ * q[j];
        } else if (k != 3) {
            // sectoral harmonic (m == n), skipped for the pre-set k==3
            one_ = SEC1_[k];
            int j = k - n - 1;
            p[k] = one_ * st * p[j];
            q[k] = one_ * (st * q[j] + ct * p[j]);
            cl[m] = cl[m - 1] * cl[1] - sl[m - 1] * sl[1];
            sl[m] = sl[m - 1] * cl[1] + cl[m - 1] * sl[1];
        }

        // synthesis in geocentric coordinates — merged coefficients C[l]
        one_ = C_[l] * rr;
        if (m == 0) {
            x = x + one_ * q[k];
            z = z - NP1_[k] * one_ * p[k];
            l = l + 1;
        } else {
            two_   = C_[l + 1] * rr;
            three_ = one_ * cl[m] + two_ * sl[m];
            x = x + three_ * q[k];
            z = z - NP1_[k] * three_ * p[k];
            if (st == 0.0) {
                y = y + (one_ * sl[m] - two_ * cl[m]) * q[k] * ct;
            } else {
                y = y + (one_ * sl[m] - two_ * cl[m]) * fm * p[k] / st;
            }
            l = l + 2;
        }
        m = m + 1;
    }

    // final coordinate conversion
    one = x;
    x   = x * cd + z * sd;
    z   = z * cd - one * sd;
    f   = std::sqrt(x * x + y * y + z * z);
}

void IGRF14Eval::cartesian(double x, double y, double z,
                           double& Bx, double& By, double& Bz, double& f) const
{
    double r     = std::sqrt(x * x + y * y + z * z);
    double theta = std::acos(z / r);           // colatitude [rad]
    double phi   = std::atan2(y, x);           // east longitude [rad]
    double colat = theta * kRadToDeg;          // [deg], double pi (rhs_particle)
    double lon   = phi   * kRadToDeg;          // [deg]
    if (lon < 0.0) lon += 360.0;

    double BN, BE, BD;                         // north / east / down [nT]
    syn(2, r, colat, lon, BN, BE, BD, f);

    double st = std::sin(theta);
    double ct = std::cos(theta);
    double sp = std::sin(phi);
    double cp = std::cos(phi);

    // same conversion as wrapper.f90 `igrf_wrapper` / `rhs_particle`
    Bx = -BD * st * cp - BN * ct * cp - BE * sp;
    By = -BD * st * sp - BN * ct * sp + BE * cp;
    Bz = -BD * ct      + BN * st;
}
