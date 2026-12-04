// driver_cpp.cc — C++ comparison driver for the IGRF14 port (IGRF14Eval).
//
// Writes:
//   cpp_syn.txt  — raw synthesis output (north/east/down, f), same grid as
//                  driver_fortran.f, for bit-exact comparison.
//   cpp_cart.txt — Cartesian output (Bx,By,Bz,f) on a geocentric grid, for
//                  comparison against the f2py module.
#include "IGRF14.hh"
#include <cstdio>
#include <cmath>

int main()
{
    const double dates[15] = {1900.0,1905.0,1950.0,1975.0,1990.0,
                              1994.9,1995.0,2000.0,2005.0,2015.0,
                              2020.0,2024.9,2025.0,2027.0,2030.0};
    const double colats[10] = {0.0,1.0,15.0,45.0,89.0,90.0,91.0,135.0,179.0,180.0};
    const double lons[9] = {0.0,1.0,30.0,90.0,179.0,180.0,270.0,359.0,360.0};
    const double rs[7] = {3486.0,3500.0,4000.0,6371.2,6500.0,7000.0,10000.0};

    FILE* f1 = fopen("cpp_syn.txt", "w");
    for (int id = 0; id < 15; ++id) {
        IGRF14Eval ev(dates[id]);
        for (int ic = 0; ic < 10; ++ic)
            for (int il = 0; il < 9; ++il)
                for (int ir = 0; ir < 7; ++ir) {
                    double BN, BE, BD, f;
                    ev.syn(2, rs[ir], colats[ic], lons[il], BN, BE, BD, f);
                    fprintf(f1, "%.17g %.17g %.17g %.17g\n", BN, BE, BD, f);
                }
    }
    fclose(f1);

    // Cartesian grid (skip the degenerate poles colat=0/180, where longitude
    // is lost in the Cartesian representation).
    const double colats_c[6] = {1.0,15.0,45.0,90.0,135.0,179.0};
    const double lons_c[7] = {0.0,1.0,30.0,90.0,180.0,270.0,359.0};
    const double rs_c[4] = {3500.0,6371.2,6500.0,7000.0};
    const double dates_c[3] = {1900.0,1995.0,2025.0};
    const double kDegToRad = 3.14159265358979323846 / 180.0;

    FILE* f2 = fopen("cpp_cart.txt", "w");
    for (int id = 0; id < 3; ++id) {
        IGRF14Eval ev(dates_c[id]);
        for (int ic = 0; ic < 6; ++ic)
            for (int il = 0; il < 7; ++il)
                for (int ir = 0; ir < 4; ++ir) {
                    double theta = colats_c[ic] * kDegToRad;
                    double phi   = lons_c[il] * kDegToRad;
                    double r = rs_c[ir];
                    double x = r * std::sin(theta) * std::cos(phi);
                    double y = r * std::sin(theta) * std::sin(phi);
                    double z = r * std::cos(theta);
                    double Bx, By, Bz, f;
                    ev.cartesian(x, y, z, Bx, By, Bz, f);
                    fprintf(f2, "%.17g %.17g %.17g %.17g\n", Bx, By, Bz, f);
                }
    }
    fclose(f2);
    return 0;
}
