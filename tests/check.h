#pragma once
#include <stdio.h>
#include <stdlib.h>
#define CHECK(what) do { if (!(what)) { printf("%s:%d failed: %s\n", __FILE__, __LINE__, #what); exit(1); } } while (0)
