#pragma once
#include "CoreMinimal.h"
#define BF_LOG(Verbosity, Fmt, ...) UE_LOG(LogTemp, Verbosity, TEXT(Fmt), ##__VA_ARGS__)
