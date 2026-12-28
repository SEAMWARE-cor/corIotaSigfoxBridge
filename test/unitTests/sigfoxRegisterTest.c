//
// FILE            sigfoxRegisterTest.c
//
// Copyright 2026 Seamware
// SPDX-License-Identifier: Apache-2.0
//
// The seam: the plugin registered, configured, given channels and stopped as the broker does it
//
#include <stdio.h>                                    // FILE, snprintf

#include "mocks.h"                                    // freadMock, mallocMock
#include "sigfoxTest.h"                               // driver, driverInit

extern void bridgeRegister(BridgeDriver* driverP);



COR_TEST(registerFillsWhatTheBrokerHas)
{
  struct { int abi; bool info; bool typed; } v[] =
  {
    { 0,                  false, false },             // from before the handshake
    { 8,                  false, false },
    { 9,                  true,  false },
    { 15,                 true,  true  },
    { BRIDGE_ABI_VERSION, true,  true  }
  };

  for (int ix = 0; ix < (int) (sizeof(v) / sizeof(v[0])); ix++)
  {
    BridgeDriver d = { .abiVersion = v[ix].abi };

    bridgeRegister(&d);
    COR_CHECK_STR(d.alias, "iotasigfox");
    COR_CHECK_INT(d.abiVersion, BRIDGE_ABI_VERSION);
    COR_CHECK((d.init != NULL) && (d.close != NULL) && (d.channelAdd != NULL) && (d.channelDel != NULL) && (d.publish != NULL));
    COR_CHECK((d.channelAddInfo  != NULL) == v[ix].info);
    COR_CHECK((d.channelTypedAdd != NULL) == v[ix].typed);
    COR_CHECK_STR(d.versionInfo(), "iotasigfox 0.1.0");
  }
}



static size_t halfRead(void* buf, size_t size, size_t n, FILE* fP)
{
  (void) buf;
  (void) size;
  (void) fP;
  return n / 2;
}

static void* noMemory(size_t size)
{
  (void) size;
  return NULL;
}

//
// listensOn - with this configuration the plugin comes up, on this port
//
static void listensOn(const char* config, int port)
{
  char expected[64];

  testBrokerForget();
  COR_CHECK_INT(driverInit(config), BRIDGE_OK);
  snprintf(expected, sizeof(expected), "httpListen iotasigfox %d\n", port);
  COR_CHECK_STR(testBrokerSaid(), expected);
  driver.close();
}

COR_TEST(theSouthboundPort)
{
  const char* port99 = "{ \"iotasigfox\": { \"southbound\": { \"port\": 99 } } }";

  listensOn(port99, 99);
  listensOn(NULL, 17428);                             // iotagent-sigfox's
  listensOn("{}", 17428);
  listensOn("not JSON", 17428);
  listensOn("{ \"iotasigfox\": 1 }", 17428);
  listensOn("{ \"iotasigfox\": { \"southbound\": {} } }", 17428);

  //
  // A file that cannot be read: the same - the broker has read it, and said so if it could not
  //
  freadMock = halfRead;
  listensOn(port99, 17428);
  freadMock  = NULL;
  mallocMock = noMemory;
  listensOn(port99, 17428);
  mallocMock = NULL;

  driver = (BridgeDriver) { .abiVersion = BRIDGE_ABI_VERSION };
  bridgeRegister(&driver);
  COR_CHECK_INT(driver.init("/no/such/file", &testBroker), BRIDGE_OK);
  driver.close();

  const char* badV[] =
  {
    "{ \"iotasigfox\": { \"southbound\": { \"port\": 0 } } }",
    "{ \"iotasigfox\": { \"southbound\": { \"port\": 65536 } } }",
    "{ \"iotasigfox\": { \"southbound\": { \"port\": \"99\" } } }",
    "{ \"iotasigfox\": { \"southbound\": { \"idField\": 7 } } }",
    "{ \"iotasigfox\": { \"southbound\": { \"idField\": \"\" } } }",
    "{ \"iotasigfox\": { \"southbound\": { \"idField\": \"0123456789012345678901234567890123456789012345678901234567890123\" } } }"
  };

  testBrokerForget();
  for (int ix = 0; ix < (int) (sizeof(badV) / sizeof(badV[0])); ix++)
    COR_CHECK_INT(driverInit(badV[ix]), BRIDGE_ERR);

  testBroker.abiVersion = 15;                         // a broker that serves no port for a plugin
  COR_CHECK_INT(driverInit(port99), BRIDGE_ERR);
  COR_CHECK_STR(testBrokerSaid(), "");
  testBroker.abiVersion = BRIDGE_ABI_VERSION;
  testBrokerAnswer      = BRIDGE_ERR;                 // the port is taken
  COR_CHECK_INT(driverInit(port99), BRIDGE_ERR);
}



COR_TEST(dataChannelsOnly)
{
  COR_CHECK_INT(driverInit(NULL), BRIDGE_OK);
  testBrokerForget();

  COR_CHECK_INT(driver.channelTypedAdd("a", BridgeChannelTypeDataChannel, BridgeChannelTopic, BridgeDirectionIn, NULL), BRIDGE_OK);
  COR_CHECK_INT(driver.channelTypedAdd("b", BridgeChannelTypeAssetChannel, BridgeChannelTopic, BridgeDirectionIn, NULL), BRIDGE_UNSUPPORTED);
  COR_CHECK_STR(testBrokerSaid(), "channelStatusIn iotasigfox b 1 the iotasigfox bridge carries DataChannels only - a callback is a record\n");

  testBrokerForget();
  testBroker.abiVersion = 11;                         // a broker with no channelStatusIn: the log has the reason
  COR_CHECK_INT(driver.channelTypedAdd("b", BridgeChannelTypeAssetChannel, BridgeChannelTopic, BridgeDirectionIn, NULL), BRIDGE_UNSUPPORTED);
  COR_CHECK_STR(testBrokerSaid(), "");

  COR_CHECK_INT(driver.channelAdd("c/1A2B", BridgeChannelTopic, BridgeDirectionIn), BRIDGE_OK);
  COR_CHECK_INT(driver.channelAddInfo("/d", BridgeChannelTopic, BridgeDirectionIn, NULL), BRIDGE_BAD_INPUT);
  COR_CHECK_INT(driver.channelDel("c/1A2B"), BRIDGE_OK);
  COR_CHECK_INT(driver.channelDel("c/1A2B"), BRIDGE_NOT_FOUND);
  COR_CHECK_INT(driver.channelDel("a"), BRIDGE_OK);
  driver.close();
}
