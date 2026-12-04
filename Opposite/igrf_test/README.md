# IGRF14 全局磁场 —— C++ 移植 + 验证 + 集成说明

把 `mypylib/igrf14.f` 的 `igrf14syn`（BGS IGRF-14 磁场合成子程序）移植成 C++ 的
`IGRF14Eval` 类，作为 `MyMagneticField` 的一个新场类型 `igrf`。已做**逐位
（bit-exact）**验证，并对循环内只依赖 (n,m) 的常数做了精确折叠优化（不引入任何
数值误差）。

---

## 1. 新增文件（都在 `Opposite/` 下，不修改你的源码）

| 文件 | 作用 |
|------|------|
| `IGRF14.hh` / `IGRF14.cc` | `IGRF14Eval`：IGRF-14 合成 + 直角坐标场（**无 GEANT4 依赖**，可独立单测） |
| `igrf14_gh.hh` | 从 `igrf14.f` 自动提取的 3840 个高斯系数（1 基址 `GH[1..3840]`） |
| `MyMagneticField_test.hh/.cc` | 在原有 `MyMagneticField` 基础上新增 `kIGRF` 场类型 + `IGRFField()`（用 `IGRF14Eval`）+ 纪元 `fIGRFDate` + 阶数 `fIGRFDegree` |
| `FieldMessenger_test.hh/.cc` | 新增宏命令 `/field/SetType igrf`、`/field/SetIGRFDate`、`/field/SetIGRFDegree` |
| `igrf_test/`（本目录） | 验证脚本 + 驱动 + 速度/误差扫描 + 本文档 |

---

## 2. 如何集成到你的源码

把 `_test` 文件**替换**回原名，并把 IGRF 三个文件加进编译：

```bash
cd Opposite
# 1) 用 _test 版本覆盖源码（建议先 diff 确认差异）
#    MyMagneticField_test.hh  -> include/MyMagneticField.hh
#    MyMagneticField_test.cc  -> src/MyMagneticField.cc
#    FieldMessenger_test.hh   -> include/FieldMessenger.hh
#    FieldMessenger_test.cc   -> src/FieldMessenger.cc

# 2) IGRF14.hh / IGRF14.cc / igrf14_gh.hh 放到 src/ 能 include 到的地方
#    （最简单：把 IGRF14.hh、igrf14_gh.hh 放 include/，IGRF14.cc 放 src/）

# 3) CMakeLists.txt 的源文件列表里加上 IGRF14.cc
```

**注意**：`MyMagneticField_test.hh` 里 `#include "IGRF14.hh"`，`IGRFField()` 调用
`fIGRFEval.cartesian(...)`。所以 `IGRF14.hh`/`igrf14_gh.hh` 必须能在编译时被找到，
`IGRF14.cc` 必须参与链接。

---

## 3. 宏文件用法

`Buildrunmac.cc` / `run.mac` 现在写的是 `/field/SetType globaldipole`。改用 IGRF14 全局场：

```macro
/field/enable true
/field/SetType igrf
/field/SetIGRFDate 2025.0     # 可选，默认 2025.0（与 Python 追踪层一致）
/field/SetIGRFDegree 13       # 可选，默认 13（完整 IGRF-14，逐位精确）
```

- `igrf` / `globaldipole` 都是**地心直角坐标系下的全局场**（z 轴 = 地理北极），
  **不需要** `/field/Geolocation`（那个命令只对 `dipole` 类型生效）。
- `globaldipole` = 只用 g10/g11/h11 的一阶偶极；`igrf` = 完整球谐展开，
  两者在低阶项上接近，但 `igrf` 更精确。
- 纪元范围 1900.0 ~ 2030.0（2030 之后精度下降，超过 2035 返回 f=1e8 哨兵值）。
- `SetIGRFDegree` 的取值与速度/误差权衡见第 7 节。

---

## 4. 验证：确保 Fortran == C++

```bash
cd Opposite/igrf_test
python3 verify.py
```

脚本做两件事，输出如下（本机实测结果）：

```
=== IGRF14Eval::syn  vs  Fortran igrf14syn  (raw north/east/down) ===
  points          : 37800
  bit-identical   : 37800 / 37800
  max |diff|      : 0.000e+00
  RESULT: BIT-EXACT  ✓

=== IGRF14Eval::cartesian  vs  f2py myigrf14.igrf_wrapper (Cartesian) ===
  points          : 2016
  max rel diff    : 2.600e-13
  RESULT: agrees to machine precision  ✓
```

- **37800 个采样点**（15 个纪元 × 10 个余纬 × 9 个经度 × 7 个半径，含两极、
  赤道、3486 km 最低有效半径、地表、轨道高度）**逐位完全一致**。
- 直角坐标场 `IGRF14Eval::cartesian` 与 Python 追踪层实际使用的 f2py `igrf_wrapper`
  一致到机器精度（残留 ~2.6e-13 相对误差来自 `igrf_wrapper` 内部
  `theta→deg→theta` 的往返舍入，属预期）。

---

## 5. 移植要点（为什么能 bit-exact，踩过的坑）

Fortran 与 C++ 结果完全一致，关键在于复现 Fortran 的**单精度字面量**：

1. **`data` 系数是单精度字面量**：`igrf14.f` 里 `-29619.4`、`-1410.3` 等是默认
   REAL（单精度），赋给双精度 `gh` 数组前先按单精度舍入。`igrf14_gh.hh` 用
   `np.float32` 做了同样的单精度舍入再转双精度（否则差 ~1e-8）。
2. **`igrf14syn` 内部的常数也是单精度**：`0.017453292`（度→弧度）、`0.2`（5 年步）、
   `6371.2`（参考半径）都是单精度字面量，C++ 侧用 `(double)(float)0.017453292`
   复现。
3. **`igrf14syn` 用单精度 `0.017453292`，而 `wrapper.f90`/`rhs_particle` 用双精度
   `π/180`**：两者不同。`IGRF14Eval::cartesian` 照 `rhs_particle` 的写法，度转换用
   双精度 `180.0/π`，最终直角坐标用原始 `theta/phi`（`sin(theta)` 而非
   `sin(colat*π/180)`）。

4. **系数表要用 ≥17 位有效数字写出**（`%.17g`），否则 C++ 头文件里系数被截断到
   15 位，引入 ~1e-12 误差（已规避）。

---

## 6. `IGRFField()` 的单位换算与防御

- GEANT4 里 `Track[0..2]` 单位是 mm；`fIGRFEval.cartesian` 需要 km 输入、返回 nT。
  所以 `IGRFField` 里：`x = Track[0]/km`（→ km），`B[0] = Bx_nT * (1e-9)*tesla`（→ tesla）。
- 防御分支：地心距离 `< 3485 km`（IGRF14 文档规定的最低有效半径）时返回零场，
  避免 `ratio=6371.2/r` 发散产生 inf/NaN。实际模拟粒子始终在 r≈6371 km 以上，不触发。

---

## 7. 速度与精度权衡

`IGRF14Eval` 每次调用约 **620 ns**（-O2）/ **1750 ns**（-O0），比已去三角化的
`GlogalDipoleField`（约 20–40 ns）慢 **~22× / ~44×**。瓶颈是 13 阶 Legendre 递推的
~104 次**串行**迭代，这是算法本身不可约的（除非降阶）。循环内只依赖 (n,m) 的
~200 次 `sqrt` 和纪元系数插值已在构造时折叠成表（不引入数值误差），所以完整 13 阶
仍逐位精确。

**唯一的进一步杠杆：降阶**（`setMaxDegree(nmx)` / 宏 `/field/SetIGRFDegree nmx`）。
这是物理近似（丢弃高阶多极子），速度/误差实测（纪元 2025，`sweep.cc`）：

| nmx | ns/call（-O2） | ns/call（-O0） | 最大场误差 vs 完整 nmx=13 | 相对误差 \|dB\|/\|B\| |
|-----|--------------|--------------|------------------------|---------------------|
| 13（完整） | 621 | 1749 | 0（bit-exact） | 0 |
| 10 | 420 | 1121 | 80 nT | 2.7e-3 |
| 8 | 312 | 814 | 331 nT | 1.2e-2 |
| 5 | 191 | 419 | 1830 nT | 6.1e-2 |
| 3 | 140 | 248 | 7708 nT | 2.3e-1 |
| 2 | 119 | 188 | 15697 nT | 5.9e-1 |
| 1（纯偶极） | 107 | 146 | 24238 nT | 9.3e-1 |

- 误差是**全场域最大**误差（多出现在南大西洋异常区 SAA），典型值小得多。
- 对 GeV 质子的轨迹弯曲，弱场下轨迹本身近直线，nmx=3–5（最坏 ~6% 局部场误差）通常
  已足够；具体取舍由你的物理目标决定。
- **注意**：`-O0`（你们当前的 Debug 编译）对递推的浮点运算惩罚很大；切到
  `-O2`/`-O3` 本身就能让完整 nmx=13 从 1749→621 ns（≈2.8×）。

## 8. 验证与扫描

```bash
cd Opposite/igrf_test
python3 verify.py        # IGRF14Eval vs Fortran：37800 点逐位一致
# 速度/误差扫描：
g++ -O2 -std=c++17 -I.. sweep.cc ../IGRF14.cc -o sweep && ./sweep
# 微基准（dipole vs igrf）：
g++ -O2 -std=c++17 -I.. bench_speed.cc ../IGRF14.cc -o bench && ./bench
```
