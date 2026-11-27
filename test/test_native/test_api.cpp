#include <cstdio>
#include <cstring>

#include "agrirover/api.h"
#include "fixture.h"

using namespace agrirover;
using namespace testkit;

namespace {

int I(ApiStatus status) { return static_cast<int>(status); }

void buildCommandBody(char* out, size_t capacity, uint32_t id,
                      const char* csrf) {
  std::snprintf(out, capacity,
                "id=%lu&mode=manual&movement=forward&pwm=64&csrf=%s",
                static_cast<unsigned long>(id), csrf);
}

}  // namespace

void test_api_telemetry_json_has_bounded_complete_state(void) {
  Fixture f;
  char json[2048];
  const size_t length = telemetryJson(f.rover.telemetry(), json, sizeof(json));
  TEST_ASSERT_TRUE(length > 0);
  TEST_ASSERT_TRUE(length < sizeof(json));
  TEST_ASSERT_NOT_NULL(std::strstr(json, "\"mode\":\"monitor\""));
  TEST_ASSERT_NOT_NULL(std::strstr(json, "\"moisture\":{"));
  TEST_ASSERT_NOT_NULL(std::strstr(json, "\"npk\":{"));
  TEST_ASSERT_NOT_NULL(std::strstr(json, "\"confirmed\":{"));
}

void test_api_command_parser_is_strict(void) {
  Command command;
  char csrf[33];

  const char* valid = "id=2&mode=manual&movement=forward&pwm=64&csrf=token123";
  TEST_ASSERT_TRUE(parseCommandBody(valid, std::strlen(valid), command, csrf));
  TEST_ASSERT_EQUAL_UINT32(2, command.id);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Mode::Manual),
                        static_cast<int>(command.mode));
  TEST_ASSERT_EQUAL_INT(static_cast<int>(Movement::Forward),
                        static_cast<int>(command.movement));
  TEST_ASSERT_EQUAL_UINT8(64, command.pwm);
  TEST_ASSERT_EQUAL_STRING("token123", csrf);

  const char* unknown = "id=2&extra=1";
  TEST_ASSERT_FALSE(
      parseCommandBody(unknown, std::strlen(unknown), command, csrf));

  const char* duplicate = "id=2&id=3";
  TEST_ASSERT_FALSE(
      parseCommandBody(duplicate, std::strlen(duplicate), command, csrf));

  const char* badPwm = "id=2&pwm=256";
  TEST_ASSERT_FALSE(parseCommandBody(badPwm, std::strlen(badPwm), command, csrf));

  const char* badMovement = "id=2&movement=sideways";
  TEST_ASSERT_FALSE(
      parseCommandBody(badMovement, std::strlen(badMovement), command, csrf));

  const char* badNumber = "id=two";
  TEST_ASSERT_FALSE(
      parseCommandBody(badNumber, std::strlen(badNumber), command, csrf));
}

void test_api_requires_session_and_csrf_for_commands(void) {
  Fixture f;
  f.arm();
  ApiGateway api(f.rover);
  char token[33];
  TEST_ASSERT_TRUE(api.issueSession(1, 10, token));

  char body[128];
  buildCommandBody(body, sizeof(body), 2, token);

  ApiRequest request;
  request.method = HttpMethod::Post;
  request.path = "/api/command";
  request.body = body;
  request.bodyLength = std::strlen(body);
  request.clientId = 1;
  request.nowMs = 10;

  TEST_ASSERT_EQUAL_INT(I(ApiStatus::Unauthorized),
                        I(api.handle(request).status));

  request.sessionToken = token;
  ApiResponse accepted = api.handle(request);
  TEST_ASSERT_EQUAL_INT(I(ApiStatus::Ok), I(accepted.status));
  TEST_ASSERT_NOT_NULL(std::strstr(accepted.body, "\"accepted\":true"));

  buildCommandBody(body, sizeof(body), 3, "wrong-csrf");
  request.bodyLength = std::strlen(body);
  TEST_ASSERT_EQUAL_INT(I(ApiStatus::Forbidden), I(api.handle(request).status));
}

void test_api_rejects_unknown_paths_and_rate_limits(void) {
  Fixture f;
  ApiGateway api(f.rover, 60000u, 3u, 1000u);

  ApiRequest request;
  request.path = "/api/missing";
  request.nowMs = 10;
  TEST_ASSERT_EQUAL_INT(I(ApiStatus::NotFound), I(api.handle(request).status));

  request.path = "/api/state";
  request.clientId = 1;
  for (int i = 0; i < 3; ++i) {
    TEST_ASSERT_EQUAL_INT(I(ApiStatus::Ok), I(api.handle(request).status));
  }
  TEST_ASSERT_EQUAL_INT(I(ApiStatus::TooManyRequests),
                        I(api.handle(request).status));

  request.nowMs = 1100;
  TEST_ASSERT_EQUAL_INT(I(ApiStatus::Ok), I(api.handle(request).status));
}
