//
// FILE            sigfoxSouthTest.c
//
// Copyright 2026 Seamware
// SPDX-License-Identifier: Apache-2.0
//
// The Sigfox backend's callbacks and their answers, on the handler the plugin gives the broker; the downlinks
//
#include <stdio.h>                                    // snprintf
#include <string.h>                                   // memset, strstr, strcmp

#include "mocks.h"                                    // *Mock
#include "sigfoxTest.h"                               // driver, driverInit

#define INFO(key, value)  "{\"key\":\"" key "\",\"value\":\"" value "\"}"



static void start(void)
{
  COR_CHECK_INT(driverInit(NULL), BRIDGE_OK);
  testBrokerForget();
}

static int channelAdd(const char* endpoint, const char* info)
{
  return driver.channelAddInfo(endpoint, BridgeChannelTopic, BridgeDirectionBoth, info);
}

//
// answers - a callback, and what it is answered
//
static void answers(const char* method, const char* path, const char* params, const char* body, int status, const char* answer)
{
  COR_CHECK_INT(testBrokerHttp(method, path, params, NULL, body), status);
  COR_CHECK_STR(testBrokerHttpBody, answer);
}



//
// iotagent-sigfox's README: this mapping, this data
//
COR_TEST(aGetAsIotagentSigfoxTakesIt)
{
  start();
  COR_CHECK_INT(channelAdd("update", "[" INFO("mapping", "counter::uint:32  param1::uint:32 param2::uint:8 tempDegreesCelsius::uint:8  voltage::uint:16") "]"), BRIDGE_OK);

  answers("GET", "/update", "id=dev1&data=000000020000000000230c6f&time=1760000000&station=0A1B", NULL, 200, "{}");
  COR_CHECK_STR(testBrokerSaid(), "sampleIn iotasigfox update {\"counter\":2,\"param1\":0,\"param2\":0,\"tempDegreesCelsius\":35,\"voltage\":3183,"
                                  "\"@deviceId\":\"dev1\",\"@data\":\"000000020000000000230c6f\",\"@time\":\"1760000000\",\"@station\":\"0A1B\"} 1760000000000000000\n");

  testBrokerForget();
  answers("GET", "//update", "device=dev2&data=", NULL, 200, "{}");                    // no id: Sigfox's own {device}. No data is data
  COR_CHECK_STR(testBrokerSaid(), "sampleIn iotasigfox update {\"@deviceId\":\"dev2\",\"@data\":\"\"} 0\n");

  answers("GET", "/update", "data=00", NULL, 400,
          "{\"name\":\"MANDATORY_FIELDS_NOT_FOUND\",\"message\":\"Some of the mandatory fields for the request were not found: [\\\"id\\\"]\"}");
  answers("GET", "/update", "id=&data=00", NULL, 400,
          "{\"name\":\"MANDATORY_FIELDS_NOT_FOUND\",\"message\":\"Some of the mandatory fields for the request were not found: [\\\"id\\\"]\"}");
  answers("GET", "/update", "id=dev1", NULL, 400,
          "{\"name\":\"MANDATORY_FIELDS_NOT_FOUND\",\"message\":\"Some of the mandatory fields for the request were not found: [\\\"data\\\"]\"}");
  answers("GET", "/update", NULL, NULL, 400,
          "{\"name\":\"MANDATORY_FIELDS_NOT_FOUND\",\"message\":\"Some of the mandatory fields for the request were not found: [\\\"id\\\",\\\"data\\\"]\"}");
  answers("GET", "/update", "id=dev1&data=0", NULL, 400, "{\"name\":\"BAD_DATA\",\"message\":\"the data is not 0 to 12 bytes of hex\"}");
  answers("GET", "/other", "id=de\"v\\1&data=00", NULL, 404, "{\"name\":\"DEVICE_NOT_FOUND\",\"message\":\"No device was found with id:de\\\"v\\\\1\"}");
  answers("GET", "/other", "id=a\tb&data=00", NULL, 404, "{\"name\":\"DEVICE_NOT_FOUND\",\"message\":\"No device was found with id:a b\"}");
  answers("PUT", "/update", "id=dev1&data=00", NULL, 405, "{\"name\":\"METHOD_NOT_ALLOWED\",\"message\":\"a callback is a GET or a POST\"}");
  answers("GET", "/", "id=dev1&data=00", NULL, 404, "{\"name\":\"NOT_FOUND\",\"message\":\"a callback's path is /<name> - /update for iotagent-sigfox's\"}");
  answers("GET", "/a/b", "id=dev1&data=00", NULL, 404, "{\"name\":\"NOT_FOUND\",\"message\":\"a callback's path is /<name> - /update for iotagent-sigfox's\"}");
  driver.close();
}



COR_TEST(aPostIsACustomCallback)
{
  start();
  COR_CHECK_INT(channelAdd("s", NULL), BRIDGE_OK);
  COR_CHECK_INT(channelAdd("s/1A2b", "[" INFO("mapping", "t::int:8") "]"), BRIDGE_OK);

  // every member a column; the device's own DataChannel, its id in any case
  answers("POST", "/s", NULL, "{\"device\":\"1a2B\",\"data\":\"F6\",\"time\":1760000100,\"seqNumber\":12,\"ack\":false,\"loc\":{\"lat\":1.5},\"x\":null}", 200, "{}");
  COR_CHECK_STR(testBrokerSaid(), "sampleIn iotasigfox s/1A2b {\"t\":-10,\"@deviceId\":\"1a2B\",\"@data\":\"F6\",\"@time\":1760000100,\"@seqNumber\":12,"
                                  "\"@ack\":false,\"@loc\":{\"lat\":1.5},\"@x\":null} 1760000100000000000\n");

  // no mapping: the data as it is. A deviceId of the callback's own is not a second @deviceId; time as a string
  testBrokerForget();
  answers("POST", "/s", NULL, "{\"id\":\"FF01\",\"deviceId\":\"other\",\"data\":\"f6\",\"time\":\"1760000100\",\"ack\":\"false\"}", 200, "{}");
  COR_CHECK_STR(testBrokerSaid(), "sampleIn iotasigfox s {\"@deviceId\":\"FF01\",\"@data\":\"f6\",\"@time\":\"1760000100\",\"@ack\":\"false\"} 1760000100000000000\n");

  // a time that is none: the broker's clock
  const char* timeV[] = { "0", "-5", "1.5", "\"\"", "\"now\"", "\"17x\"", "true", "9223372037", "99999999999999999" };
  for (int ix = 0; ix < (int) (sizeof(timeV) / sizeof(timeV[0])); ix++)
  {
    char body[128];

    testBrokerForget();
    snprintf(body, sizeof(body), "{\"id\":\"FF01\",\"data\":\"\",\"time\":%s}", timeV[ix]);
    answers("POST", "/s", NULL, body, 200, "{}");
    COR_CHECK(strstr(testBrokerSaid(), "} 0\n") != NULL);
  }
  testBrokerForget();
  answers("POST", "/s", NULL, "{\"id\":\"FF01\",\"data\":\"\",\"time\":9223372036}", 200, "{}");
  COR_CHECK(strstr(testBrokerSaid(), "} 9223372036000000000\n") != NULL);

  answers("POST", "/s", NULL, "[]",         400, "{\"name\":\"BAD_PAYLOAD\",\"message\":\"a POST callback's body is a JSON object\"}");
  answers("POST", "/s", NULL, "{\"id\":",   400, "{\"name\":\"BAD_PAYLOAD\",\"message\":\"a POST callback's body is a JSON object\"}");
  answers("POST", "/s", NULL, NULL,         400, "{\"name\":\"BAD_PAYLOAD\",\"message\":\"a POST callback's body is a JSON object\"}");
  answers("POST", "/s", NULL, "{\"id\":7,\"data\":7}", 400,
          "{\"name\":\"MANDATORY_FIELDS_NOT_FOUND\",\"message\":\"Some of the mandatory fields for the request were not found: [\\\"id\\\",\\\"data\\\"]\"}");
  answers("POST", "/s", NULL, "{\"id\":\"FF01\",\"data\":\"xy\"}", 400, "{\"name\":\"BAD_DATA\",\"message\":\"the data is not 0 to 12 bytes of hex\"}");

  testBrokerHttpTooBig = 1;
  answers("POST", "/s", NULL, NULL,         413, "{\"name\":\"PAYLOAD_TOO_LARGE\",\"message\":\"the callback is over 1 MB\"}");
  testBrokerHttpTooBig = 0;

  char body[4096];                                    // a message is cut, not overrun
  memset(body, '"', sizeof(body));
  body[200] = 0;
  for (int ix = 0; ix < 200; ix += 2)
    body[ix] = '\\';
  char post[5000];
  snprintf(post, sizeof(post), "{\"id\":\"%s\",\"data\":\"\"}", body);
  COR_CHECK_INT(testBrokerHttp("POST", "/other", NULL, NULL, post), 404);
  COR_CHECK(strcmp(&testBrokerHttpBody[strlen(testBrokerHttpBody) - 4], "\\\"\"}") == 0);
  driver.close();
}



COR_TEST(theParameterThatNamesTheDevice)
{
  COR_CHECK_INT(driverInit("{ \"iotasigfox\": { \"southbound\": { \"idField\": \"dev\" } } }"), BRIDGE_OK);
  testBrokerForget();
  COR_CHECK_INT(channelAdd("s", NULL), BRIDGE_OK);

  answers("GET",  "/s", "dev=A1&id=B2&data=", NULL, 200, "{}");
  answers("POST", "/s", NULL, "{\"dev\":\"A1\",\"id\":\"B2\",\"data\":\"\"}", 200, "{}");
  COR_CHECK_STR(testBrokerSaid(), "sampleIn iotasigfox s {\"@deviceId\":\"A1\",\"@data\":\"\",\"@id\":\"B2\"} 0\n"
                                  "sampleIn iotasigfox s {\"@deviceId\":\"A1\",\"@data\":\"\",\"@id\":\"B2\"} 0\n");
  answers("GET", "/s", "id=A1&data=", NULL, 400,
          "{\"name\":\"MANDATORY_FIELDS_NOT_FOUND\",\"message\":\"Some of the mandatory fields for the request were not found: [\\\"dev\\\"]\"}");
  driver.close();
}



COR_TEST(endpointsAreChecked)
{
  const char* badV[]  = { "", "/s", "s/", "s/a/b", "s/a\"b" };
  const char* infoV[] =
  {
    "[" INFO("mapping", "t::double:8") "]", "[" INFO("downlinkMapping", "t::double:8") "]", "[" INFO("downlinkMapping", "a::uint:64 b::uint:8") "]",
    "[" INFO("maping", "t::int:8") "]", "[{\"key\":\"mapping\"}]", "[{\"value\":\"t::int:8\"}]", "[{\"key\":\"mapping\",\"value\":8}]", "[{\"key\":1,\"value\":\"x\"}]", "[1]",
    "[" INFO("mapping", "t::int:8") ",{}]"
  };
  char name[600];

  start();

  for (int ix = 0; ix < (int) (sizeof(badV) / sizeof(badV[0])); ix++)
    COR_CHECK_INT(channelAdd(badV[ix], NULL), BRIDGE_BAD_INPUT);

  for (int ix = 0; ix < (int) (sizeof(infoV) / sizeof(infoV[0])); ix++)
  {
    COR_CHECK_INT(channelAdd("s", infoV[ix]), BRIDGE_BAD_INPUT);
    COR_CHECK_INT(driver.channelDel("s"), BRIDGE_NOT_FOUND);
  }

  memset(name, 'n', sizeof(name));
  name[512] = 0;
  COR_CHECK_INT(channelAdd(name, NULL), BRIDGE_BAD_INPUT);
  name[511] = 0;
  COR_CHECK_INT(channelAdd(name, NULL), BRIDGE_OK);
  driver.close();
}



COR_TEST(aWriteIsTheNextDownlink)
{
  start();
  COR_CHECK_INT(channelAdd("l",      "[" INFO("downlinkMapping", "led::uint:8 period::uint:16 armed:3:bool:0") "]"), BRIDGE_OK);
  COR_CHECK_INT(channelAdd("l/A1B2", "[" INFO("downlinkMapping", "led::uint:8 period::uint:16 armed:3:bool:0") "]"), BRIDGE_OK);
  COR_CHECK_INT(channelAdd("m",      "[" INFO("mapping", "kwh::uint:16") "]"), BRIDGE_OK);

  answers("GET", "/l", "id=A1B2&data=&ack=true", NULL, 204, NULL);                     // none queued

  // two writes, one downlink; the device named by the endpoint, and by the fragment, in any case
  COR_CHECK_INT(driver.publish("l/A1B2", "{\"led\":1,\"@x\":5}"), BRIDGE_OK);
  COR_CHECK_INT(driver.publish("l", "{\"@deviceId\":\"a1b2\",\"period\":600,\"armed\":true}"), BRIDGE_OK);
  COR_CHECK_INT(driver.publish("l", "{\"@deviceId\":\"C3D4\",\"led\":255}"), BRIDGE_OK);
  answers("GET",  "/l", "id=A1B2&data=&ack=false", NULL, 200, "{}");                   // it stays queued
  answers("POST", "/l", NULL, "{\"device\":\"A1B2\",\"data\":\"\",\"ack\":1}", 200, "{}");
  answers("POST", "/l", NULL, "{\"device\":\"A1B2\",\"data\":\"\",\"ack\":true}", 200, "{\"A1B2\":{\"downlinkData\":\"0102580100000000\"}}");
  answers("POST", "/l", NULL, "{\"device\":\"A1B2\",\"data\":\"\",\"ack\":\"true\"}", 204, NULL);
  answers("GET",  "/l", "id=C3D4&data=&ack=true", NULL, 200, "{\"C3D4\":{\"downlinkData\":\"ff00000000000000\"}}");

  COR_CHECK_INT(driver.publish("none", "{\"led\":1}"), BRIDGE_NOT_FOUND);
  COR_CHECK_INT(driver.publish("m", "{\"@deviceId\":\"A1\",\"kwh\":1}"), BRIDGE_UNSUPPORTED);
  COR_CHECK_INT(driver.publish("l", "{\"led\":1}"), BRIDGE_BAD_INPUT);                 // which device?
  COR_CHECK_INT(driver.publish("l", "{\"@deviceId\":\"\",\"led\":1}"), BRIDGE_BAD_INPUT);
  COR_CHECK_INT(driver.publish("l", "{\"@deviceId\":\"a\\\"b\",\"led\":1}"), BRIDGE_BAD_INPUT);
  COR_CHECK_INT(driver.publish("l", "{\"@deviceId\":\"a\\\\b\",\"led\":1}"), BRIDGE_BAD_INPUT);
  COR_CHECK_INT(driver.publish("l", "[1]"), BRIDGE_BAD_INPUT);
  COR_CHECK_INT(driver.publish("l", "{\"led\":"), BRIDGE_BAD_INPUT);

  // whole or not at all: the downlink queued stays as it was
  COR_CHECK_INT(driver.publish("l/A1B2", "{\"led\":7}"), BRIDGE_OK);
  COR_CHECK_INT(driver.publish("l/A1B2", "{\"led\":9,\"period\":70000}"), BRIDGE_BAD_INPUT);
  COR_CHECK_INT(driver.publish("l/A1B2", "{\"brightness\":9}"), BRIDGE_BAD_INPUT);
  answers("GET", "/l", "id=A1B2&data=&ack=true", NULL, 200, "{\"A1B2\":{\"downlinkData\":\"0700000000000000\"}}");

  // 4096 devices wait, not one more
  char json[64];
  for (int ix = 0; ix < 4096; ix++)
  {
    snprintf(json, sizeof(json), "{\"@deviceId\":\"%x\",\"led\":1}", ix);
    COR_CHECK_INT(driver.publish("l", json), BRIDGE_OK);
  }
  COR_CHECK_INT(driver.publish("l", "{\"@deviceId\":\"FFFF\",\"led\":1}"), BRIDGE_ERR);
  COR_CHECK_INT(driver.publish("l", "{\"@deviceId\":\"FFF\",\"led\":2}"), BRIDGE_OK);  // one that waits
  answers("GET", "/l", "id=FFF&data=&ack=true", NULL, 200, "{\"FFF\":{\"downlinkData\":\"0200000000000000\"}}");
  COR_CHECK_INT(driver.publish("l", "{\"@deviceId\":\"FFFF\",\"led\":1}"), BRIDGE_OK);
  driver.close();                                     // and they are all freed
}



// -----------------------------------------------------------------------------
//
// Out of memory: the nth allocation from now on
//
static int  failAt = 0;
static bool failed = false;

static bool fails(void)
{
  if ((failAt == 0) || (--failAt > 0))
    return false;
  failed = true;
  return true;
}

static void* callocFails(size_t n, size_t size) { return fails() ? NULL : __real_calloc(n, size); }
static char* strdupFails(const char* s)         { return fails() ? NULL : __real_strdup(s);       }
static void* mallocFails(size_t size)           { return fails() ? NULL : __real_malloc(size);    }

static char* allocFails(CorAlloc* kaP, unsigned long long size)
{
  return fails() ? NULL : __real_corAlloc(kaP, size);
}

static CorNode* objectFails(CorAlloc* kaP, const char* name)
{
  return fails() ? NULL : __real_corTreeObject(kaP, name);
}

COR_TEST(noMemoryForAnEndpoint)
{
  start();
  callocMock = callocFails;
  strdupMock = strdupFails;

  int n;
  for (n = 1; ; n++)                                  // the endpoint, the info's copy, three strings: BRIDGE_ERR - nothing is wrong with what is asked for
  {
    failed = false;
    failAt = n;
    int r = channelAdd("s/A1", "[" INFO("mapping", "t::int:8") "]");
    failAt = 0;
    if (failed == false)
    {
      COR_CHECK_INT(r, BRIDGE_OK);
      break;
    }
    COR_CHECK_INT(r, BRIDGE_ERR);
    COR_CHECK_INT(driver.channelDel("s/A1"), BRIDGE_NOT_FOUND);
  }
  COR_CHECK_INT(n, 6);
  driver.close();
}

COR_TEST(noMemoryForADownlink)
{
  start();
  COR_CHECK_INT(channelAdd("l/A1", "[" INFO("downlinkMapping", "led::uint:8") "]"), BRIDGE_OK);
  callocMock = callocFails;
  strdupMock = strdupFails;

  for (int n = 1; n <= 3; n++)                        // the fragment's copy, the downlink, its device
  {
    failed = false;
    failAt = n;
    COR_CHECK_INT(driver.publish("l/A1", "{\"led\":1}"), BRIDGE_ERR);
    COR_CHECK(failed);
  }
  failAt = 0;
  answers("GET", "/l", "id=A1&data=&ack=true", NULL, 204, NULL);

  // no memory for the answer: the downlink is not lost
  COR_CHECK_INT(driver.publish("l/A1", "{\"led\":1}"), BRIDGE_OK);
  failAt = 1;
  answers("GET", "/l", "id=A1&data=&ack=true", NULL, 500, NULL);
  answers("GET", "/l", "id=A1&data=&ack=true", NULL, 200, "{\"A1\":{\"downlinkData\":\"0100000000000000\"}}");
  driver.close();
}

COR_TEST(noMemoryForACallback)
{
  const char* oom = "{\"name\":\"INTERNAL_ERROR\",\"message\":\"out of memory\"}";

  start();
  COR_CHECK_INT(channelAdd("s", "[" INFO("mapping", "t::char:2") "]"), BRIDGE_OK);

  corTreeObjectMock = objectFails;
  failAt = 1;
  answers("GET", "/s", "id=A1&data=4142", NULL, 500, oom);
  corTreeObjectMock = NULL;

  corAllocMock = allocFails;                          // the field; a column's name
  for (int n = 1; n <= 2; n++)
  {
    failAt = n;
    answers("GET", "/s", "id=A1&data=4142&time=5", NULL, 500, oom);
  }
  int refused = 0;                                    // a POST: its body cannot be read (400), then as a GET's
  int lost    = 0;
  for (int n = 1; ; n++)
  {
    failed = false;
    failAt = n;
    int status = testBrokerHttp("POST", "/s", NULL, NULL, "{\"id\":\"A1\",\"data\":\"4142\",\"x\":5}");
    failAt = 0;
    if (failed == false)
      break;
    COR_CHECK_STR(testBrokerSaid(), "");
    COR_CHECK((status == 400) || (status == 500));
    refused += (status == 400);
    lost    += (status == 500);
  }
  COR_CHECK((refused > 0) && (lost > 0));
  testBrokerForget();
  corAllocMock = NULL;

  mallocMock = mallocFails;                           // the record's text
  failAt = 1;
  answers("GET", "/s", "id=A1&data=4142", NULL, 500, oom);
  mallocMock = NULL;

  strdupMock = strdupFails;                           // the answer
  failAt = 1;
  COR_CHECK_STR(testBrokerSaid(), "");
  answers("GET", "/s", "id=A1&data=4142", NULL, 500, NULL);
  driver.close();
}
