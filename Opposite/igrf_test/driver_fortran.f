      program test_igrf_fortran
c     Reference driver: compiles the ORIGINAL BGS igrf14.f `igrf14syn`
c     and writes its raw output (north/east/down, f) for a grid of points.
      implicit double precision (a-h,o-z)
      double precision dates(15), colats(10), lons(9), rs(7)
      double precision BN,BE,BD,f
      data dates /1900.0d0,1905.0d0,1950.0d0,1975.0d0,1990.0d0,
     1            1994.9d0,1995.0d0,2000.0d0,2005.0d0,2015.0d0,
     2            2020.0d0,2024.9d0,2025.0d0,2027.0d0,2030.0d0/
      data colats/0.0d0,1.0d0,15.0d0,45.0d0,89.0d0,90.0d0,91.0d0,
     1            135.0d0,179.0d0,180.0d0/
      data lons  /0.0d0,1.0d0,30.0d0,90.0d0,179.0d0,180.0d0,270.0d0,
     1            359.0d0,360.0d0/
      data rs    /3486.0d0,3500.0d0,4000.0d0,6371.2d0,6500.0d0,
     1            7000.0d0,10000.0d0/

      open(unit=11, file='fortran_syn.txt', status='replace')
      do 100 id=1,15
        do 110 ic=1,10
          do 120 il=1,9
            do 130 ir=1,7
              call igrf14syn(0, dates(id), 2, rs(ir),
     1                       colats(ic), lons(il), BN, BE, BD, f)
              write(11,'(es25.17,1x,es25.17,1x,es25.17,1x,es25.17)')
     1              BN, BE, BD, f
  130       continue
  120     continue
  110   continue
  100 continue
      close(11)
      end
