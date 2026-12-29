//
// FILE            sigfoxTest.c
//
// Copyright 2026 Seamware
// SPDX-License-Identifier: Apache-2.0
//
#include <stdio.h>                                    // remove
#include <stdlib.h>                                   // mkstemp
#include <string.h>                                   // strlen
#include <unistd.h>                                   // write, close

#include "sigfoxTest.h"                               // Own interface

extern void bridgeRegister(BridgeDriver* driverP);

BridgeDriver driver;



int driverInit(const char* config)
{
  char file[] = "/tmp/sigfoxTestXXXXXX";

  if (config != NULL)
  {
    int fd = mkstemp(file);

    COR_CHECK_INT(write(fd, config, strlen(config)), strlen(config));
    close(fd);
  }

  driver            = (BridgeDriver) { 0 };
  driver.abiVersion = BRIDGE_ABI_VERSION;
  bridgeRegister(&driver);

  int r = driver.init((config != NULL) ? file : NULL, &testBroker);

  if (config != NULL)
    remove(file);
  return r;
}
