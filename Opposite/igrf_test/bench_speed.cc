// bench_speed.cc — micro-benchmark: GlogalDipoleField vs IGRF14Eval per-call.
//
// Replicates the *pure math* of MyMagneticField::GlogalDipoleField (the kernel
// already de-trigged by the user) and calls IGRF14Eval::cartesian.  No Geant4
// dependency, so it can be built standalone.  (For the full degree sweep, see
// sweep.cc.)
//
// Both kernels are fed the SAME geocentric Cartesian point.  Dipole uses mm
// (Track in mm, a = 6371.2 km), IGRF uses km, but the arithmetic shape is what
// matters for timing, not the unit constants.
//
// Build:
//   g++ -O2 -std=c++17 -I.. bench_speed.cc ../IGRF14.cc -o bench_speed
//   g++ -O0 -std=c++17 -I.. bench_speed.cc ../IGRF14.cc -o bench_speed_O0
#include "IGRF14.hh"
#include <chrono>
#include <cstdio>
#include <cmath>

// ---- GlogalDipoleField kernel (copied from src/MyMagneticField.cc) ----
static inline void glogal_dipole(double x, double y, double z,
                                 double& Bx, double& By, double& Bz)
{
    double a = 6371.2e6;                 // 6371.2 km in mm
    double g0 = -29404.8 * 1e-9;         // tesla (dipole coeffs)
    double g1 = -1450.9  * 1e-9;
    double h1 =  4652.5  * 1e-9;

    double r = std::sqrt(x*x + y*y + z*z);
    double rho = std::sqrt(x*x + y*y);
    double cos_theta = z / r;
    double sin_theta = rho / r;
    double phi = std::atan2(y, x);
    double cos_phi = x / rho;
    double sin_phi = y / rho;
    double coeff = a * a * a / (r * r * r);

    double Br = 2 * coeff * (g0*cos_theta + (g1*cos_phi + h1*sin_phi)*sin_theta);
    double Bt = -coeff * (-g0*sin_theta + (g1*cos_phi + h1*sin_phi)*cos_theta);
    double Bp = -coeff * (-g1*sin_phi + h1*cos_phi);

    Bx = Br*sin_theta*cos_phi + Bt*cos_theta*cos_phi - Bp*sin_phi;
    By = Br*sin_theta*sin_phi + Bt*cos_theta*sin_phi + Bp*cos_phi;
    Bz = Br*cos_theta - Bt*sin_theta;
}

// ---- IGRF path, matching MyMagneticField_test.cc::IGRFField ----
static IGRF14Eval g_igrf(2025.0);
static inline void igrf_field(double x, double y, double z,
                              double& Bx, double& By, double& Bz)
{
    double r2 = x*x + y*y + z*z;
    if (r2 < 3485.0 * 3485.0) { Bx = By = Bz = 0.0; return; }
    double f;
    g_igrf.cartesian(x, y, z, Bx, By, Bz, f);
    Bx *= 1e-9; By *= 1e-9; Bz *= 1e-9;
}

// A few representative points (geocentric Cartesian, in km for IGRF, mm for dipole).
// r ~ 7071 km, i.e. LEO, both off-axis so neither is degenerate.
static const double PTS[][3] = {
    {5000.0,  3000.0,  4000.0},
    {6371.0,     0.0,     0.0},
    {   0.0,     0.0,  6371.0},
    {6500.0, -2000.0, -1500.0},
    {4000.0,  4000.0,  4000.0},
};

template <class F>
static double timeit(F fn, const char* name, long N)
{
    double acc = 0.0;
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < N; ++i) {
        const double* p = PTS[i % 5];
        double Bx, By, Bz;
        fn(p[0], p[1], p[2], Bx, By, Bz);
        acc += Bx + By + Bz;
    }
    auto t1 = std::chrono::steady_clock::now();
    double ns = std::chrono::duration<double, std::nano>(t1 - t0).count() / (double)N;
    printf("  %-18s %10.1f ns/call   (acc=%g)\n", name, ns, acc);
    return ns;
}

int main(int argc, char** argv)
{
    long N = (argc > 1) ? atol(argv[1]) : 5000000L;

    printf("== per-call cost, N = %ld ==\n", N);
    double t_dip = timeit([](double x,double y,double z,double& bx,double& by,double& bz)
                          { glogal_dipole(x,y,z,bx,by,bz); }, "dipole", N);
    double t_igr = timeit([](double x,double y,double z,double& bx,double& by,double& bz)
                          { igrf_field(x,y,z,bx,by,bz); }, "igrf14", N);
    printf("  igrf/dipole ratio = %.1f x\n", t_igr / t_dip);
    return 0;
}
