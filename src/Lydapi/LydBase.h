#pragma once
#include "rack.hpp"
#include <math.h>

const extern float _PI;
const extern float _H_PI;
const extern float _2_PI; 
const extern double _2PIto1;
const extern float _sqrt_2;
const extern float _inv_sqrt_2;

//must include in order such that functions are available cascading downward

#include "LydFrame.h"
#include "LydCommon.h"
#include "LydButton.h"
#include "LydConversion.h"
#include "LydGenerators.h"
#include "LydWindowFunc.h"
#include "LydBuffers.h"
#include "LydMatrix.h"
#include "LydTime.h"
#include "LydComponent.h"
#include "LydFilter.h"
#include "LydDelayLine.h"
