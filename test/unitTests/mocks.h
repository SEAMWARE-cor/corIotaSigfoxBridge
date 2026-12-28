#ifndef TEST_MOCKS_H_
#define TEST_MOCKS_H_

//
// FILE            mocks.h
//
// Copyright 2026 Seamware
// SPDX-License-Identifier: Apache-2.0
//
// The functions that a unit test can replace (corBase corUnitTest.h, COR_MOCK) - one line each, the makefile reads them
//
#include <stdio.h>                                    // FILE
#include <stdlib.h>                                   // size_t

#include "corAlloc/CorAlloc.h"                        // CorAlloc
#include "corBase/corUnitTest.h"                      // COR_MOCK
#include "corTree/CorNode.h"                          // CorNode

COR_MOCK(void*, malloc, (size_t size), (size))
COR_MOCK(void*, calloc, (size_t n, size_t size), (n, size))
COR_MOCK(char*, strdup, (const char* s), (s))
COR_MOCK(size_t, fread, (void* buf, size_t size, size_t n, FILE* fP), (buf, size, n, fP))
COR_MOCK(char*, corAlloc, (CorAlloc* kaP, unsigned long long size), (kaP, size))
COR_MOCK(CorNode*, corTreeObject, (CorAlloc* kaP, const char* name), (kaP, name))
COR_MOCK(CorNode*, corTreeInteger, (CorAlloc* kaP, const char* name, long long value), (kaP, name, value))

#endif  // TEST_MOCKS_H_
