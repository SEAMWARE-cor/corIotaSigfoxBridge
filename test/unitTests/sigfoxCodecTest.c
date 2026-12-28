//
// FILE            sigfoxCodecTest.c
//
// Copyright 2026 Seamware
// SPDX-License-Identifier: Apache-2.0
//
// Payload formats, the data they decode and encode. The first vectors are the Sigfox backend's own, its documentation of the
// custom payload configuration; the numbers' are two's complement and IEEE 754
//
#include <math.h>                                     // INFINITY
#include <stdio.h>                                    // snprintf
#include <stdlib.h>                                   // rand_r
#include <string.h>                                   // memcmp, memset, strlen

#include "corAlloc/corAllocBufferInit.h"              // corAllocBufferInit
#include "corAlloc/corAllocBufferReset.h"             // corAllocBufferReset
#include "corJson/corJsonRender.h"                    // corJsonFastRender
#include "corTree/corTreeBuilder.h"                   // corTreeObject, corTreeString, corTreeInteger, ...

#include "../../src/sigfoxCodec.h"                    // sigfox*
#include "mocks.h"                                    // corAllocMock, corTreeIntegerMock
#include "sigfoxTest.h"                               // COR_TEST, COR_CHECK*



//
// decoded - hex data by a format, as JSON
//
static const char* decoded(const char* format, const char* hex)
{
  static char    json[4096];
  static char    buf[8 * 1024];
  unsigned char  data[12];
  SigfoxFormat   f;
  char           why[256];
  CorAlloc       ka;
  unsigned char* exact;
  int            len = sigfoxHexDecode(hex, data, sizeof(data));

  if (sigfoxFormatParse(format, &f, why, sizeof(why)) == false)
    return "format refused";
  if (len < 0)
    return "not hex";

  exact = malloc(len + 1);                            // of just that size: the sanitizers see a read past it
  exact = realloc(exact, (len > 0) ? len : 1);
  memcpy(exact, data, len);

  corAllocBufferInit(&ka, buf, sizeof(buf), 8 * 1024, NULL, "test");
  CorNode* recordP = corTreeObject(&ka, NULL);
  COR_CHECK(sigfoxDecode(&ka, &f, exact, len, recordP));
  corJsonFastRender(recordP, json);
  corAllocBufferReset(&ka, false);
  free(exact);
  return json;
}



COR_TEST(theSigfoxBackendsExamples)
{
  COR_CHECK_STR(decoded("int1::uint:8 int2::uint:8",               "1234"),   "{\"int1\":18,\"int2\":52}");
  COR_CHECK_STR(decoded("b1::bool:7 b2::bool:6 i1:1:uint:16",      "C01234"), "{\"b1\":true,\"b2\":true,\"i1\":4660}");
  COR_CHECK_STR(decoded("b1::bool:7 b2::bool:6 i1:1:uint:16",      "801234"), "{\"b1\":true,\"b2\":false,\"i1\":4660}");
  COR_CHECK_STR(decoded("str::char:6 i1::uint:16 i2::uint:32",     "41424344454601234567890A"), "{\"str\":\"ABCDEF\",\"i1\":291,\"i2\":1164413194}");
  COR_CHECK_STR(decoded("str::char:6 i1::uint:16 i2::uint:32",     "41424344450001234567890A"), "{\"str\":\"ABCDE\",\"i1\":291,\"i2\":1164413194}");
}



COR_TEST(theReadmesExample)
{
  const char* format = "temp:0:int:16:little-endian hum::uint:8 door:3:bool:7 alarm:3:bool:0 level:4:float:32 tag:8:char:4";

  COR_CHECK_STR(decoded(format, "83ff378041aa666641423132"), "{\"temp\":-125,\"hum\":55,\"door\":true,\"alarm\":false,\"level\":21.3,\"tag\":\"AB12\"}");
  COR_CHECK_STR(decoded(format, "83ff378041aa6666414231"),   "{\"temp\":-125,\"hum\":55,\"door\":true,\"alarm\":false,\"level\":21.3}");
  COR_CHECK_STR(decoded(format, "83ff3780"),                 "{\"temp\":-125,\"hum\":55,\"door\":true,\"alarm\":false}");
  COR_CHECK_STR(decoded(format, "83"),                       "{}");
  COR_CHECK_STR(decoded(format, ""),                         "{}");
}



COR_TEST(numbers)
{
  COR_CHECK_STR(decoded("v::uint:8",                 "ff"),               "{\"v\":255}");
  COR_CHECK_STR(decoded("v::uint:24",                "010203"),           "{\"v\":66051}");
  COR_CHECK_STR(decoded("v::uint:24:little-endian",  "010203"),           "{\"v\":197121}");
  COR_CHECK_STR(decoded("v::uint:32:big-endian",     "ffffffff"),         "{\"v\":4294967295}");
  COR_CHECK_STR(decoded("v::uint:64",                "7fffffffffffffff"), "{\"v\":9223372036854775807}");
  COR_CHECK_STR(decoded("v::int:8",                  "80"),               "{\"v\":-128}");
  COR_CHECK_STR(decoded("v::int:8",                  "7f"),               "{\"v\":127}");
  COR_CHECK_STR(decoded("v::int:24",                 "ffffff"),           "{\"v\":-1}");
  COR_CHECK_STR(decoded("v::int:56",                 "80000000000000"),   "{\"v\":-36028797018963968}");
  COR_CHECK_STR(decoded("v::int:64",                 "8000000000000000"), "{\"v\":-9223372036854775808}");
  COR_CHECK_STR(decoded("v::int:64:little-endian",   "feffffffffffffff"), "{\"v\":-2}");

  COR_CHECK_STR(decoded("v::float:32",               "3fc00000"),         "{\"v\":1.5}");
  COR_CHECK_STR(decoded("v::float:32:little-endian", "0000c0bf"),         "{\"v\":-1.5}");
  COR_CHECK_STR(decoded("v::float:32",               "42d45f23"),         "{\"v\":106.185814}");     // 9 digits, when 8 are not the float
  COR_CHECK_STR(decoded("v::float:64",               "3fb999999999999a"), "{\"v\":0.1}");
  COR_CHECK_STR(decoded("v::float:32",               "7f800000"),         "{\"v\":null}");           // infinity, NaN: no JSON number
  COR_CHECK_STR(decoded("v::float:32",               "7fc00000"),         "{\"v\":null}");
  COR_CHECK_STR(decoded("v::float:64",               "fff0000000000000"), "{\"v\":null}");

  // past what a JSON integer is here: a number all the same
  double d = strtod(strchr(decoded("v::uint:64", "ffffffffffffffff"), ':') + 1, NULL);
  COR_CHECK(d == 18446744073709551616.0);

  COR_CHECK_STR(decoded("v::char:4", "41\x00"), "{}");
  COR_CHECK_STR(decoded("v::char:4", "41e92207"), "{\"v\":\"A?\\\"?\"}");                            // not ASCII, a control character: '?'
}



COR_TEST(formatsThatAreRefused)
{
  const char* v[][2] =
  {
    { "",                              "no fields" },
    { " \t\r\n",                       "no fields" },
    { "a",                             "'a' is not <name>:<byte index>:<type>:<arguments>" },
    { "a::uint",                       "'a' is not <name>:<byte index>:<type>:<arguments>" },
    { "::uint:8",                      "'' is not <name>:<byte index>:<type>:<arguments>" },
    { "a::uint:8:big-endian:x",        "'a' is not <name>:<byte index>:<type>:<arguments>" },
    { "a::uint:",                      "field 'a': '' is not a number" },
    { "a::uint:8x",                    "field 'a': '8x' is not a number" },
    { "a::uint:0",                     "field 'a': uint of 0 bits - 8, 16, ... 64 (a field of fewer bits is not built)" },
    { "a::uint:12",                    "field 'a': uint of 12 bits - 8, 16, ... 64 (a field of fewer bits is not built)" },
    { "a::int:72",                     "field 'a': int of 72 bits - 8, 16, ... 64 (a field of fewer bits is not built)" },
    { "a::uint:-8",                    "field 'a': uint of -8 bits - 8, 16, ... 64 (a field of fewer bits is not built)" },
    { "a::uint:16:middle-endian",      "field 'a': 'middle-endian' is little-endian or big-endian" },
    { "a::float:16",                   "field 'a': a float is 32 or 64 bits" },
    { "a::bool:8",                     "field 'a': a bool's bit is 0 to 7" },
    { "a::bool:-1",                    "field 'a': a bool's bit is 0 to 7" },
    { "a::char:0",                     "field 'a': a char field is 1 to 12 bytes" },
    { "a::char:13",                    "field 'a': a char field is 1 to 12 bytes" },
    { "a::double:8",                   "field 'a': type 'double' - uint, int, float, bool or char" },
    { "a::bool:1:little-endian",       "field 'a': type 'bool:...:little-endian' - uint, int, float, bool or char" },
    { "a:12:uint:8",                   "field 'a': the byte index '12' is 0 to 11" },
    { "a:-1:uint:8",                   "field 'a': the byte index '-1' is 0 to 11" },
    { "a:1x:uint:8",                   "field 'a': the byte index '1x' is 0 to 11" },
    { "a:11:uint:16",                  "field 'a' ends past the 12 bytes of a Sigfox message" },
    { "a::uint:64 b::uint:64",         "field 'b' ends past the 12 bytes of a Sigfox message" },
    { "a::uint:8 b::uint:8 a::int:8",  "two fields named 'a'" }
  };
  SigfoxFormat f;
  char         why[256];
  char         text[2100];

  for (int ix = 0; ix < (int) (sizeof(v) / sizeof(v[0])); ix++)
  {
    COR_CHECK(sigfoxFormatParse(v[ix][0], &f, why, sizeof(why)) == false);
    COR_CHECK_STR(why, v[ix][1]);
  }

  memset(text, 'n', sizeof(text));
  strcpy(&text[64], "::uint:8");                      // a name of 64
  COR_CHECK(sigfoxFormatParse(text, &f, why, sizeof(why)) == false);
  COR_CHECK(strncmp(why, "the field name 'nnn", 19) == 0);
  strcpy(&text[63], "::uint:8");
  COR_CHECK(sigfoxFormatParse(text, &f, why, sizeof(why)));

  memset(text, ' ', sizeof(text));
  text[2048] = 0;
  COR_CHECK(sigfoxFormatParse(text, &f, why, sizeof(why)) == false);
  COR_CHECK_STR(why, "the format is too long");

  int at = 0;                                         // 32 fields, and one more
  for (int ix = 0; ix < 33; ix++)
  {
    at += snprintf(&text[at], sizeof(text) - at, "f%d:%d:bool:%d\n", ix, ix / 8, ix % 8);
    COR_CHECK(sigfoxFormatParse(text, &f, why, sizeof(why)) == (ix < 32));
  }
  COR_CHECK_STR(why, "more than 32 fields");
}



COR_TEST(whereAFieldIs)
{
  SigfoxFormat f;
  char         why[256];

  // a bool after a bool in its byte, any other after the bytes of the one before it - wherever that one was
  COR_CHECK(sigfoxFormatParse("a::bool:0 b::bool:1 c::uint:16 d::bool:3 e:1:uint:8 g::uint:8", &f, why, sizeof(why)));
  int byteV[] = { 0, 0, 1, 3, 1, 2 };
  COR_CHECK_INT(f.fields, 6);
  for (int ix = 0; ix < 6; ix++)
    COR_CHECK_INT(f.fieldV[ix].byte, byteV[ix]);
  COR_CHECK_INT(f.length, 4);
}



COR_TEST(hex)
{
  unsigned char bytes[4];
  char          text[9];

  COR_CHECK_INT(sigfoxHexDecode("", bytes, 4), 0);
  COR_CHECK_INT(sigfoxHexDecode("00fFAb10", bytes, 4), 4);
  COR_CHECK(memcmp(bytes, "\x00\xff\xab\x10", 4) == 0);
  COR_CHECK_INT(sigfoxHexDecode("00ffab1011", bytes, 4), -1);
  COR_CHECK_INT(sigfoxHexDecode("0", bytes, 4), -1);
  COR_CHECK_INT(sigfoxHexDecode("0g", bytes, 4), -1);
  COR_CHECK_INT(sigfoxHexDecode("0/", bytes, 4), -1);
  COR_CHECK_INT(sigfoxHexDecode("@0", bytes, 4), -1);
  COR_CHECK_INT(sigfoxHexDecode("0\xe9", bytes, 4), -1);
  COR_CHECK_INT(sigfoxHexDecode("0x", bytes, 4), -1);
  sigfoxHexEncode((const unsigned char*) "\x00\xff\xab\x10", 4, text);
  COR_CHECK_STR(text, "00ffab10");
}



//
// encoded - a value in field v of a format, in a frame of zeros, as hex; or why not
//
static const char* encoded(const char* format, CorNode* valueP)
{
  static char   text[32];
  unsigned char frame[12] = { 0 };
  SigfoxFormat  f;
  char          why[256];

  COR_CHECK(sigfoxFormatParse(format, &f, why, sizeof(why)));

  const char* refused = sigfoxEncode(&f, "v", valueP, frame);

  if (refused != NULL)
    return refused;
  sigfoxHexEncode(frame, f.length, text);
  return text;
}

COR_TEST(aValueIntoItsField)
{
  CorAlloc ka;
  char     buf[16 * 1024];
  double   two53 = 9007199254740992.0;

  corAllocBufferInit(&ka, buf, sizeof(buf), 8 * 1024, NULL, "test");

  #define INT(i)    corTreeInteger(&ka, "v", i)
  #define FLOAT(d)  corTreeFloat(&ka, "v", d)
  #define STRING(s) corTreeString(&ka, "v", s)
  #define BOOL(b)   corTreeBoolean(&ka, "v", b)
  const char* range = "out of the field's range";

  COR_CHECK_STR(encoded("v::uint:8",  INT(255)),  "ff");
  COR_CHECK_STR(encoded("v::uint:8",  INT(256)),  range);
  COR_CHECK_STR(encoded("v::uint:8",  INT(-1)),   range);
  COR_CHECK_STR(encoded("v::int:8",   INT(-128)), "80");
  COR_CHECK_STR(encoded("v::int:8",   INT(-129)), range);
  COR_CHECK_STR(encoded("v::int:8",   INT(127)),  "7f");
  COR_CHECK_STR(encoded("v::int:8",   INT(128)),  range);
  COR_CHECK_STR(encoded("v::uint:16:little-endian", INT(600)), "5802");
  COR_CHECK_STR(encoded("v:1:uint:16", INT(600)), "000258");
  COR_CHECK_STR(encoded("v::uint:64", INT(9223372036854775807LL)),      "7fffffffffffffff");
  COR_CHECK_STR(encoded("v::uint:64", INT(-1)),   range);
  COR_CHECK_STR(encoded("v::int:64",  INT(-9223372036854775807LL - 1)), "8000000000000000");

  COR_CHECK_STR(encoded("v::uint:8",  FLOAT(200.0)),  "c8");                    // 200.0 is an integer
  COR_CHECK_STR(encoded("v::int:16",  FLOAT(-2.0)),   "fffe");
  COR_CHECK_STR(encoded("v::uint:8",  FLOAT(1.5)),    "not an integer");
  COR_CHECK_STR(encoded("v::uint:8",  FLOAT(256.0)),  range);
  COR_CHECK_STR(encoded("v::uint:8",  FLOAT(-1.0)),   range);
  COR_CHECK_STR(encoded("v::int:8",   FLOAT(-129.0)), range);
  COR_CHECK_STR(encoded("v::int:64",  FLOAT(1024 * two53)), range);             // 2^63
  COR_CHECK_STR(encoded("v::int:64",  FLOAT(-1024 * two53)), "8000000000000000");
  COR_CHECK_STR(encoded("v::uint:64", FLOAT(1024 * two53)),  "8000000000000000");
  COR_CHECK_STR(encoded("v::uint:64", FLOAT(2048 * two53)),  range);
  COR_CHECK_STR(encoded("v::uint:8",  STRING("1")),   "not an integer");
  COR_CHECK_STR(encoded("v::uint:8",  BOOL(true)),    "not an integer");

  COR_CHECK_STR(encoded("v::float:32", FLOAT(1.5)),   "3fc00000");
  COR_CHECK_STR(encoded("v::float:32", FLOAT(21.3)),  "41aa6666");
  COR_CHECK_STR(encoded("v::float:32:little-endian", INT(-2)), "000000c0");
  COR_CHECK_STR(encoded("v::float:64", FLOAT(0.1)),   "3fb999999999999a");
  COR_CHECK_STR(encoded("v::float:32", FLOAT(1e39)),  range);                   // it would be infinity
  COR_CHECK_STR(encoded("v::float:32", FLOAT(-1e39)), range);
  COR_CHECK_STR(encoded("v::float:32", STRING("1")),  "not a number");

  COR_CHECK_STR(encoded("v::bool:7", BOOL(true)),     "80");
  COR_CHECK_STR(encoded("v::bool:7", INT(1)),         "not a boolean");
  COR_CHECK_STR(encoded("v::char:4", STRING("AB")),   "41420000");
  COR_CHECK_STR(encoded("v::char:4", STRING("ABCD")), "41424344");
  COR_CHECK_STR(encoded("v::char:4", STRING("ABCDE")), "longer than the field");
  COR_CHECK_STR(encoded("v::char:4", INT(1)),         "not a string");
  COR_CHECK_STR(encoded("w::uint:8", INT(1)),         "no such field in the downlink format");

  //
  // What is there already: a bool's bit alone is written, a string's bytes are
  //
  SigfoxFormat  f;
  char          why[256];
  unsigned char frame[3] = { 0xFF, 0xFF, 0xFF };

  COR_CHECK(sigfoxFormatParse("v::bool:3 s:1:char:2", &f, why, sizeof(why)));
  COR_CHECK(sigfoxEncode(&f, "v", BOOL(false), frame) == NULL);
  COR_CHECK(sigfoxEncode(&f, "s", STRING("A"), frame) == NULL);
  COR_CHECK(memcmp(frame, "\xf7" "A\x00", 3) == 0);

  corAllocBufferReset(&ka, false);
}



//
// Any format there is, any data: nothing is read past the data, and what is decoded and encoded again is the data
//
COR_TEST(anyFormatAnyData)
{
  const char*  typeV[] = { "uint:8", "uint:16:little-endian", "uint:32", "int:24", "int:48:little-endian", "int:56", "bool:5", "char:3", "x:1", "uint:7" };
  unsigned int seed    = 3;

  for (int round = 0; round < 20000; round++)
  {
    SigfoxFormat f;
    char         text[256] = "";
    char         why[64];
    int          at = 0;

    for (int fields = 1 + rand_r(&seed) % 4, ix = 0; ix < fields; ix++)
    {
      at += snprintf(&text[at], sizeof(text) - at, "f%d:", ix);
      if (rand_r(&seed) % 2)
        at += snprintf(&text[at], sizeof(text) - at, "%d", rand_r(&seed) % 13);
      at += snprintf(&text[at], sizeof(text) - at, ":%s ", typeV[rand_r(&seed) % 10]);
    }

    if (sigfoxFormatParse(text, &f, why, sizeof(why)) == false)
      continue;

    CorAlloc       ka;
    char           buf[2048];
    int            len       = rand_r(&seed) % 13;
    unsigned char* data      = malloc((len > 0) ? len : 1);
    unsigned char  frame[12] = { 0 };

    for (int ix = 0; ix < len; ix++)
      data[ix] = rand_r(&seed);

    corAllocBufferInit(&ka, buf, sizeof(buf), 8 * 1024, NULL, "test");
    CorNode* recordP = corTreeObject(&ka, NULL);
    COR_CHECK(sigfoxDecode(&ka, &f, data, len, recordP));

    int ix = 0;
    for (CorNode* memberP = recordP->value.head; memberP != NULL; memberP = memberP->next, ix++)
    {
      while (strcmp(f.fieldV[ix].name, memberP->name) != 0)
        ix++;
      SigfoxField* fP = &f.fieldV[ix];
      COR_CHECK(sigfoxEncode(&f, memberP->name, memberP, frame) == NULL);
      if (fP->type == SigfoxBool)
        COR_CHECK_INT((frame[fP->byte] >> fP->bit) & 1, (data[fP->byte] >> fP->bit) & 1);
      else if (fP->type != SigfoxChar)
        COR_CHECK(memcmp(&frame[fP->byte], &data[fP->byte], fP->size) == 0);
    }

    corAllocBufferReset(&ka, false);
    free(data);
  }
}



static char* noAlloc(CorAlloc* kaP, unsigned long long size)
{
  (void) kaP;
  (void) size;
  return NULL;
}

static CorNode* noInteger(CorAlloc* kaP, const char* name, long long value)
{
  (void) kaP;
  (void) name;
  (void) value;
  return NULL;
}

COR_TEST(noMemoryForAField)
{
  CorAlloc     ka;
  char         buf[2048];
  SigfoxFormat f;
  char         why[64];

  corAllocBufferInit(&ka, buf, sizeof(buf), 8 * 1024, NULL, "test");
  CorNode* recordP = corTreeObject(&ka, NULL);

  COR_CHECK(sigfoxFormatParse("s::char:2", &f, why, sizeof(why)));
  corAllocMock = noAlloc;
  COR_CHECK(sigfoxDecode(&ka, &f, (const unsigned char*) "ab", 2, recordP) == false);
  corAllocMock = NULL;

  COR_CHECK(sigfoxFormatParse("i::uint:8", &f, why, sizeof(why)));
  corTreeIntegerMock = noInteger;
  COR_CHECK(sigfoxDecode(&ka, &f, (const unsigned char*) "ab", 2, recordP) == false);
  COR_CHECK(recordP->value.head == NULL);
  corAllocBufferReset(&ka, false);
}
