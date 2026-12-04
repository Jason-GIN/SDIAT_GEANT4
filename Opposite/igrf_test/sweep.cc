// sweep.cc — speed + error vs harmonic degree for the IGRF14Eval.
//
// For each max degree nmx in {1,2,3,5,8,10,13}:
//   (a) measures per-call cost [ns] on a representative LEO point;
//   (b) samples a geocentric grid and reports the field error introduced by
//       truncation, relative to the FULL nmx=13 model:
//         - max |B_trunc - B_full| over components [nT]
//         - max relative total-field error  |B_trunc|-|B_full| / |B_full|
//
// The full model (nmx=13) is bit-exact to IGRF-14, so these errors are the
// *physical* error of dropping higher multipoles — not numerical noise.
//
// Build:
//   g++ -O2 -std=c++17 -I.. sweep.cc ../IGRF14.cc -o sweep
#include "IGRF14.hh"
#include <chrono>
#include <cstdio>
#include <cmath>
#include <cstring>

static double bench(int nmx, long N)
{
    IGRF14Eval ev(2025.0, nmx);
    double acc = 0.0;
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < N; ++i) {
        double x = 5000.0 + (double)(i % 100);
        double y = 3000.0;
        double z = 4000.0;
        double Bx, By, Bz, f;
        ev.cartesian(x, y, z, Bx, By, Bz, f);
        acc += Bx + By + Bz;
    }
    auto t1 = std::chrono::steady_clock::now();
    double ns = std::chrono::duration<double, std::nano>(t1 - t0).count() / (double)N;
    (void)acc;
    return ns;
}

int main(int argc, char** argv)
{
    long N = (argc > 1) ? atol(argv[1]) : 2000000L;
    const int degrees[] = {1, 2, 3, 5, 8, 10, 13};
    const int ndeg = 7;

    printf("== speed (epoch 2025, LEO point, %ld iters) ==\n", N);
    printf("  %-4s %10s %12s\n", "nmx", "ns/call", "rel vs nmx13");
    double t13 = 0.0;
    for (int i = 0; i < ndeg; ++i) {
        double t = bench(degrees[i], N);
        if (degrees[i] == 13) t13 = t;
        printf("  %-4d %10.1f %11s\n", degrees[i], t,
               t13 > 0 ? "" : "");
    }
    // reprint with ratio (two passes are cheap)
    printf("\n  %-4s %10s %12s\n", "nmx", "ns/call", "speedup/nmx13");
    for (int i = 0; i < ndeg; ++i) {
        double t = bench(degrees[i], N);
        printf("  %-4d %10.1f %11.2fx\n", degrees[i], t, t13 / t);
    }

    // ---- error vs full model ----
    printf("\n== field error vs full nmx=13 (epoch 2025) ==\n");
    printf("  %-4s %16s %16s %18s\n", "nmx", "max|dB| (nT)", "max rel |dB|/|B|", "surface max|dB|");
    IGRF14Eval full(2025.0, 13);

    // grid: colat 0..180 step 3, lon 0..357 step 3, radii surface..10000 km
    const double rs[6] = {6371.2, 6500.0, 7000.0, 8000.0, 10000.0, 20000.0};
    const double kDeg = 3.14159265358979323846 / 180.0;

    for (int i = 0; i < ndeg; ++i) {
        if (degrees[i] == 13) continue;
        IGRF14Eval tr(2025.0, degrees[i]);
        double maxd = 0.0, maxrel = 0.0, maxd_surf = 0.0;
        for (int c = 0; c <= 180; c += 3) {
            double ct = std::cos(c * kDeg), st = std::sin(c * kDeg);
            for (int l = 0; l < 360; l += 3) {
                double cp = std::cos(l * kDeg), sp = std::sin(l * kDeg);
                for (int ir = 0; ir < 6; ++ir) {
                    double r = rs[ir];
                    double x = r * st * cp, y = r * st * sp, z = r * ct;
                    double Bx1, By1, Bz1, f1, Bx2, By2, Bz2, f2;
                    full.cartesian(x, y, z, Bx1, By1, Bz1, f1);
                    tr.cartesian(x, y, z, Bx2, By2, Bz2, f2);
                    double dx = Bx1 - Bx2, dy = By1 - By2, dz = Bz1 - Bz2;
                    double d = std::sqrt(dx*dx + dy*dy + dz*dz);
                    if (d > maxd) maxd = d;
                    double rel = d / f1;
                    if (rel > maxrel) maxrel = rel;
                    if (ir == 0 && d > maxd_surf) maxd_surf = d;
                }
            }
        }
        printf("  %-4d %16.2f %16.3e %18.2f\n", degrees[i], maxd, maxrel, maxd_surf);
    }
    return 0;
}
