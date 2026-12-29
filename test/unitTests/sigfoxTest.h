#ifndef TEST_SIGFOXTEST_H_
#define TEST_SIGFOXTEST_H_

//
// FILE            sigfoxTest.h
//
// Copyright 2026 Seamware
// SPDX-License-Identifier: Apache-2.0
//
// What the unit tests share: the plugin registered and started as the broker does it
//
#include "corBase/corUnitTest.h"                      // COR_TEST, COR_CHECK*
#include "corBridge/BridgeDriver.h"                   // BridgeDriver
#include "corBridge/bridgeTestBroker.h"               // testBroker, testBrokerSaid, testBrokerHttp

extern BridgeDriver  driver;                          // the plugin's, once driverInit is called

extern int           driverInit(const char* config);  // bridgeRegister, and init with a file that holds config (NULL: no file)

#endif  // TEST_SIGFOXTEST_H_
