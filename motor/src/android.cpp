// SPDX-License-Identifier: MIT
#include "android.h"

#include <android/asset_manager.h>
#include <android/input.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <unistd.h>

extern int AndroidMain(void* param, IApp* app);             // do motor
extern JNIEnv* pMainJavaEnv;
extern bool (*gFingerEvent)(const AInputEvent*);
int atelie_main(int argc, char** argv);                     // o `main` do jogo: `atelie_program`, no CMake, troca o nome dele

namespace atelie {
extern AAssetManager* package_files;                        // de image.cpp
namespace android {
static android_app* app;
static Touches touches;

static bool finger_event(const AInputEvent* e) {
    if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION || (AInputEvent_getSource(e) & AINPUT_SOURCE_TOUCHSCREEN) != AINPUT_SOURCE_TOUCHSCREEN) return false;
    const int action = AMotionEvent_getAction(e), what = action & AMOTION_EVENT_ACTION_MASK;
    const auto which = size_t((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
    const auto move = [&](size_t i) { touches.move(AMotionEvent_getPointerId(e, i), AMotionEvent_getX(e, i), AMotionEvent_getY(e, i)); };
    switch (what) {
        case AMOTION_EVENT_ACTION_DOWN:
        case AMOTION_EVENT_ACTION_POINTER_DOWN: touches.down(AMotionEvent_getPointerId(e, which), AMotionEvent_getX(e, which), AMotionEvent_getY(e, which)); break;
        case AMOTION_EVENT_ACTION_MOVE: for (size_t i = 0; i < AMotionEvent_getPointerCount(e); i++) move(i); break;
        case AMOTION_EVENT_ACTION_UP:
        case AMOTION_EVENT_ACTION_POINTER_UP: move(which), touches.up(AMotionEvent_getPointerId(e, which)); break;
        case AMOTION_EVENT_ACTION_CANCEL: touches.cancel(); break;
        default: break;
    }
    return true;
}

std::vector<Finger> take_fingers(bool& lost) { return touches.take(lost); }

bool has_vulkan() {
    JNIEnv* j = pMainJavaEnv;
    jobject activity = app->activity->clazz;
    jobject packages = j->CallObjectMethod(activity, j->GetMethodID(j->GetObjectClass(activity), "getPackageManager", "()Landroid/content/pm/PackageManager;"));
    constexpr jint Version11 = 1 << 22 | 1 << 12;
    return j->CallBooleanMethod(packages, j->GetMethodID(j->GetObjectClass(packages), "hasSystemFeature", "(Ljava/lang/String;I)Z"), j->NewStringUTF("android.hardware.vulkan.version"), Version11);
}

int run(IApp* program) { return AndroidMain(app, program); }
}  // namespace android
}  // namespace atelie

void android_main(android_app* a) {
    using namespace atelie;
    android::app = a, package_files = a->activity->assetManager, gFingerEvent = android::finger_event;
    chdir(a->activity->internalDataPath);                   // o que o jogo grava por caminho relativo fica na pasta dele
    static char name[] = "jogo";
    char* arguments[] = {name, nullptr};
    atelie_main(1, arguments);
    ANativeActivity_finish(a->activity);
}
