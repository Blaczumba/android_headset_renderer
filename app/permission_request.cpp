#include "permission_request.h"

#include <android_native_app_glue.h>

bool isEyeTrackingPermitted(ANativeActivity* activity) {
  JNIEnv* env = nullptr;
  activity->vm->AttachCurrentThread(&env, nullptr);

  jclass activityClass = env->GetObjectClass(activity->clazz);
  jmethodID checkSelfPermissionMethod = env->GetMethodID(activityClass, "checkSelfPermission", "(Ljava/lang/String;)I");

  jstring permissionString = env->NewStringUTF("com.oculus.permission.EYE_TRACKING");
  jint result = env->CallIntMethod(activity->clazz, checkSelfPermissionMethod, permissionString);

  env->DeleteLocalRef(permissionString);
  env->DeleteLocalRef(activityClass);
  activity->vm->DetachCurrentThread();

  // PERMISSION_GRANTED is 0
  return (result == 0);
}

void requestEyeTrackingPermission(ANativeActivity* activity) {
  JNIEnv* env = nullptr;
  activity->vm->AttachCurrentThread(&env, nullptr);

  jclass activityClass = env->GetObjectClass(activity->clazz);
  jmethodID requestPermissionsMethod = env->GetMethodID(activityClass, "requestPermissions", "([Ljava/lang/String;I)V");

  jstring permissionString = env->NewStringUTF("com.oculus.permission.EYE_TRACKING");
  jobjectArray permissionArray = env->NewObjectArray(1, env->FindClass("java/lang/String"), permissionString);

  // Pass arbitrary request code, e.g., 0
  env->CallVoidMethod(activity->clazz, requestPermissionsMethod, permissionArray, 0);

  env->DeleteLocalRef(permissionString);
  env->DeleteLocalRef(permissionArray);
  env->DeleteLocalRef(activityClass);
  activity->vm->DetachCurrentThread();
}