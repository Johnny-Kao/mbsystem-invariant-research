#include <cmath>
#include <memory>
#include <cstdio>
#include "gtest/gtest.h"
#include "mbio/mb_define.h"
#include "mbio/mb_io.h"
#include "mbio/mb_status.h"

namespace {
constexpr double pi = 3.14159265358979323846;
constexpr double rad = pi / 180.0;

TEST(ResearchNavigation, WrappedLongitudeMidpoint) {
  auto io = std::make_unique<mb_io_struct>();
  io->lonflip = 0;
  int error = MB_ERROR_NO_ERROR;
  ASSERT_EQ(MB_SUCCESS, mb_navint_add(0, io.get(), 1000.0, 179.99999, 0.0, &error));
  ASSERT_EQ(MB_SUCCESS, mb_navint_add(0, io.get(), 1001.0, -179.99999, 0.0, &error));
  double lon = 0, lat = 0, speed = 0;
  ASSERT_EQ(MB_SUCCESS, mb_navint_interp(0, io.get(), 1000.5, 90.0, 0.0, &lon, &lat, &speed, &error));
  std::printf("NAV longitude=%.12f latitude=%.12f speed_kmh=%.12f\n", lon, lat, speed);
  EXPECT_NEAR(0.0, std::remainder(lon - 180.0, 360.0), 1e-8);
  EXPECT_NEAR(0.0, lat, 1e-8);
  // Independent equatorial WGS84 arc length: ~2.2264 m over one second.
  const double expected_speed = 6378137.0 * 0.00002 * rad * 3.6;
  EXPECT_NEAR(expected_speed, speed, 0.02);
}

TEST(ResearchNavigation, OrdinaryLongitudeControl) {
  auto io = std::make_unique<mb_io_struct>();
  int error = MB_ERROR_NO_ERROR;
  ASSERT_EQ(MB_SUCCESS, mb_navint_add(0, io.get(), 1000.0, 10.0, 0.0, &error));
  ASSERT_EQ(MB_SUCCESS, mb_navint_add(0, io.get(), 1001.0, 10.00002, 0.0, &error));
  double lon = 0, lat = 0, speed = 0;
  ASSERT_EQ(MB_SUCCESS, mb_navint_interp(0, io.get(), 1000.5, 90.0, 0.0, &lon, &lat, &speed, &error));
  EXPECT_NEAR(10.00001, lon, 1e-8);
  EXPECT_NEAR(6378137.0 * 0.00002 * rad * 3.6, speed, 0.02);
}

struct Model {
  void *ptr = nullptr;
  ~Model() { if (ptr) { int error = MB_ERROR_NO_ERROR; mb_rt_deall(0, &ptr, &error); } }
};

TEST(ResearchAcoustics, HomogeneousLayerUpwardRay) {
  Model model;
  double d[] = {0.0, 1000.0}, c[] = {1500.0, 1500.0};
  int error = MB_ERROR_NO_ERROR;
  ASSERT_EQ(MB_SUCCESS, mb_rt_init(0, 2, d, c, &model.ptr, &error));
  for (const double angle : {60.0, 120.0}) {
    SCOPED_TRACE(angle);
    double x=0, z=0, tt=0;
    int stat=0;
    ASSERT_EQ(MB_SUCCESS, mb_rt(0, model.ptr, 500.0, angle, 0.1, 0,
                              1500.0, 0.0, 0, nullptr, nullptr, nullptr, nullptr,
                              &x, &z, &tt, &stat, &error));
    const double expected_x = 150.0 * std::sin(angle * rad);
    const double expected_z = 500.0 + 150.0 * std::cos(angle * rad);
    std::printf("RAY angle=%.1f x=%.12f expected_x=%.12f z=%.12f expected_z=%.12f t=%.12f stat=%d\n",
                angle, x, expected_x, z, expected_z, tt, stat);
    EXPECT_NEAR(expected_x, x, 1e-6);
    EXPECT_NEAR(expected_z, z, 1e-6);
    EXPECT_NEAR(0.1, tt, 1e-10);
  }
}

TEST(ResearchAcoustics, TurningRayEnteringHomogeneousLayer) {
  Model model;
  double d[] = {0.0, 100.0, 300.0}, c[] = {1500.0, 1500.0, 1550.0};
  int error = MB_ERROR_NO_ERROR;
  ASSERT_EQ(MB_SUCCESS, mb_rt_init(0, 3, d, c, &model.ptr, &error));
  const double angle = 80.0, p = std::sin(angle * rad) / 1500.0;
  // For c(z)=c0+g(z-z0), the two-way return time to z0 is 2 acosh(1/(p*c0))/g.
  const double return_time = 2.0 * std::acosh(1.0/(p*1500.0)) / 0.25;
  const double t = return_time + 0.1;
  const double expected_x = 2.0 * std::cos(angle*rad) / (p*0.25) + 0.1 * 1500.0 * std::sin(angle*rad);
  const double expected_z = 100.0 - 0.1 * 1500.0 * std::cos(angle*rad);
  double x=0, z=0, tt=0; int stat=0;
  ASSERT_EQ(MB_SUCCESS, mb_rt(0, model.ptr, 100.0, angle, t, 0, 1500.0, 0.0, 0,
                            nullptr, nullptr, nullptr, nullptr, &x, &z, &tt, &stat, &error));
  std::printf("TURN x=%.12f expected_x=%.12f z=%.12f expected_z=%.12f t=%.12f expected_t=%.12f stat=%d\n",
              x, expected_x, z, expected_z, tt, t, stat);
  EXPECT_NEAR(expected_x, x, 1e-4);
  EXPECT_NEAR(expected_z, z, 1e-4);
  EXPECT_NEAR(t, tt, 1e-8);
}
}  // namespace
