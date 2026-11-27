#include <unity.h>

#include <cstring>

#include "agrirover/device.h"

using namespace agrirover;

void test_device_auth_generates_and_verifies_setup_key(void) {
  DeviceAuth auth;
  TEST_ASSERT_FALSE(auth.verifySetupKey("00000000000000000000000000000000"));

  TEST_ASSERT_TRUE(auth.generateSetupKey(0x12345678u, 0x9ABCDEF0u));
  TEST_ASSERT_EQUAL_size_t(32u, std::strlen(auth.setupKey()));
  TEST_ASSERT_TRUE(auth.verifySetupKey(auth.setupKey()));

  char wrong[33];
  std::memcpy(wrong, auth.setupKey(), sizeof(wrong));
  wrong[0] = wrong[0] == '0' ? '1' : '0';
  TEST_ASSERT_FALSE(auth.verifySetupKey(wrong));
  TEST_ASSERT_FALSE(auth.verifySetupKey("short"));

  TEST_ASSERT_FALSE(DeviceAuth::validWifiCredentials("", "12345678"));
  TEST_ASSERT_FALSE(DeviceAuth::validWifiCredentials("router", "short"));
  TEST_ASSERT_TRUE(DeviceAuth::validWifiCredentials("router", "12345678"));
  TEST_ASSERT_TRUE(auth.setWifiCredentials("router", "12345678"));
  TEST_ASSERT_TRUE(auth.hasWifiCredentials());
  TEST_ASSERT_EQUAL_STRING("router", auth.wifiSsid());
  auth.clearWifiCredentials();
  TEST_ASSERT_FALSE(auth.hasWifiCredentials());
  TEST_ASSERT_EQUAL_STRING("", auth.wifiSsid());

  TEST_ASSERT_FALSE(auth.setWallClock(0));
  TEST_ASSERT_FALSE(auth.wallClockValid());
  TEST_ASSERT_TRUE(auth.setWallClock(1700000000123LL));
  TEST_ASSERT_TRUE(auth.wallClockValid());
  TEST_ASSERT_EQUAL_INT64(1700000000123LL, auth.wallClockEpochMs());
  TEST_ASSERT_FALSE(auth.commissioned());
}

void test_device_command_preparation_injects_id_and_csrf(void) {
  const char body[] = "mode=manual&arm=1";
  char prepared[320];
  TEST_ASSERT_TRUE(prepareCommandBody(body, std::strlen(body), prepared,
                                      sizeof(prepared), 42u, "abc123"));
  TEST_ASSERT_EQUAL_STRING("id=42&mode=manual&arm=1&csrf=abc123", prepared);
  TEST_ASSERT_TRUE(hasFormKey(prepared, std::strlen(prepared), "id"));
  TEST_ASSERT_TRUE(hasFormKey(prepared, std::strlen(prepared), "csrf"));

  const char withId[] = "id=7&mode=monitor";
  TEST_ASSERT_TRUE(prepareCommandBody(withId, std::strlen(withId), prepared,
                                      sizeof(prepared), 99u, "token"));
  TEST_ASSERT_EQUAL_STRING("id=7&mode=monitor&csrf=token", prepared);

  const char bad[] = "mode=manual<script>";
  TEST_ASSERT_FALSE(prepareCommandBody(bad, std::strlen(bad), prepared,
                                       sizeof(prepared), 1u, "token"));
  TEST_ASSERT_FALSE(prepareCommandBody(body, std::strlen(body), prepared,
                                       sizeof(prepared), 0u, "token"));
}

void test_device_forms_are_bounded_and_decoded(void) {
  TEST_ASSERT_TRUE(validFormBody("ssid=lab&pass=12345678", 22u));
  TEST_ASSERT_FALSE(validFormBody("ssid=lab<script>", 16u));

  char value[64];
  const char encoded[] = "ssid=lab%20one&pass=12345678";
  TEST_ASSERT_TRUE(
      formValue(encoded, std::strlen(encoded), "ssid", value, sizeof(value), true));
  TEST_ASSERT_EQUAL_STRING("lab one", value);

  TEST_ASSERT_TRUE(
      formValue(encoded, std::strlen(encoded), "pass", value, sizeof(value), false));
  TEST_ASSERT_EQUAL_STRING("12345678", value);
  TEST_ASSERT_FALSE(
      formValue(encoded, std::strlen(encoded), "missing", value, sizeof(value), false));
  size_t decodedLength = 0;
  TEST_ASSERT_FALSE(urlDecode("%ZZ", 3u, value, sizeof(value), decodedLength));

  const char cookie[] = "other=1; agrirover_session=0123456789abcdef0123456789abcdef";
  char token[33];
  TEST_ASSERT_TRUE(cookieToken(cookie, token));
  TEST_ASSERT_EQUAL_STRING("0123456789abcdef0123456789abcdef", token);
  TEST_ASSERT_FALSE(cookieToken("agrirover_session=short", token));
}

void test_device_telemetry_augmentation_distinguishes_clocks(void) {
  DeviceAuth auth;
  TEST_ASSERT_TRUE(auth.setWallClock(1700000000000LL));
  const char telemetry[] =
      "{\"mode\":\"monitor\",\"arming\":\"disarmed\",\"samples\":3}";
  char out[512];
  const size_t length = augmentTelemetryJson(
      telemetry, DeviceTransport::DeviceUncommissioned, 12345u, auth, out,
      sizeof(out));
  TEST_ASSERT_TRUE(length > 0u);
  TEST_ASSERT_NOT_NULL(std::strstr(out, "\"transport\":\"device_uncommissioned\""));
  TEST_ASSERT_NOT_NULL(std::strstr(out, "\"commissioned\":false"));
  TEST_ASSERT_NOT_NULL(std::strstr(out, "\"wallClockValid\":true"));
  TEST_ASSERT_NOT_NULL(std::strstr(out, "\"wallClockEpochMs\":1700000000000"));
  TEST_ASSERT_NOT_NULL(std::strstr(out, "\"deviceTimeMs\":12345"));
  TEST_ASSERT_EQUAL_INT('\0', out[length]);
}
