#pragma once

#include <android_native_app_glue.h>

bool isEyeTrackingPermitted(ANativeActivity* activity);

void requestEyeTrackingPermission(ANativeActivity* activity);