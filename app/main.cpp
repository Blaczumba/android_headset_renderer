#include <android_native_app_glue.h>

#include <spdlog/sinks/android_sink.h>
#include <spdlog/spdlog.h>
#include <jni.h>

#include "xr/openxr/presentation/presentation.h"
#include "xr/openxr/platform/android_platform.h"
#include "xr/openxr/graphics_context/graphics_api_vulkan.h"
#include "xr/openxr/wrapper/session/session.h"
#include "xr/openxr/platform/events_manager.h"
#include "xr/openxr/input_manager/input_manager.h"
#include "xr/openxr/space_manager/space_manager.h"
#include "platform/file_loader/android_file_loader.h"
#include "common/model_loader/tiny_gltf_loader/tiny_gltf_loader.h"
#include "platform/window/window_android.h"
#include "platform/events_manager/events_manager_android.h"
#include "engine/simulation.h"
#include "engine/input_manager.h"
#include "engine/frame_composer_xr.h"
#include "platform/system.h"
#include "permission_request.h"

namespace {

struct AppState {
  bool resumed = false;
};

void AppHandleCmd(struct android_app* app, int32_t cmd) {
  auto* appState = reinterpret_cast<AppState*>(app->userData);
  switch (cmd) {
    case APP_CMD_START:
    {
      spdlog::info("APP_CMD_START onStart()");
      break;
    }
    case APP_CMD_RESUME:
    {
      spdlog::info("APP_CMD_RESUME onResume()");
      appState->resumed = true;
      break;
    }
    case APP_CMD_PAUSE:
    {
      spdlog::info("APP_CMD_PAUSE onPause()");
      appState->resumed = false;
      break;
    }
    case APP_CMD_STOP:
    {
      spdlog::info("APP_CMD_STOP onStop()");
      break;
    }
    case APP_CMD_DESTROY:
    {
      spdlog::info("APP_CMD_DESTROY onDestroy()");
      break;
    }
    case APP_CMD_INIT_WINDOW:
    {
      spdlog::info("APP_CMD_INIT_WINDOW surfaceCreated()");
      break;
    }
    case APP_CMD_TERM_WINDOW:
    {
      spdlog::info("APP_CMD_TERM_WINDOW surfaceDestroyed()");
      break;
    }
  }
}

}

void android_main(struct android_app *app) {
  try {
    auto android_logger =
        spdlog::android_logger_mt("android", "spdlog-android");
#ifdef NDEBUG
    android_logger->set_level(spdlog::level::info);
#else
    android_logger->set_level(spdlog::level::trace);
#endif
    spdlog::set_default_logger(android_logger);

    if(!isEyeTrackingPermitted(app->activity)) {
      requestEyeTrackingPermission(app->activity);
    }

    AppState appState;
    JNIEnv* env;
    app->activity->vm->AttachCurrentThread(&env, nullptr);
    app->userData = &appState;
    app->onAppCmd = AppHandleCmd;

    common::setAssetmanager(app->activity->assetManager);

    platform::WindowAndroid window(*app);
    platform::AndroidFileLoader fileLoader(app->activity->assetManager);
    platform::System system(fileLoader);

    xr::openxr::AndroidPlatform platform(app);
    xr::openxr::GraphicsApiVulkan graphicsApi;
    xr::openxr::Core core = xr::openxr::Core::create(platform, graphicsApi);
    std::unique_ptr<xr::openxr::GraphicsContext> graphicsContext = graphicsApi.createContext(core.getXrInstance(), core.getXrSystemId());
    xr::openxr::Session session = xr::openxr::Session::create(core.getXrInstance(), core.getXrSystemId(), graphicsContext->getBinding());

    platform::EventsManagerAndroid eventsManager(*app);
    xr::openxr::EventsManager sessionEventManager(core, session, eventsManager);
    eventsManager.setTimeoutPredicate([&]{
      return !sessionEventManager.isSessionRunning() && !appState.resumed && !window.shouldClose();
    });

    std::unique_ptr<xr::openxr::Presentation> presentation = xr::openxr::Presentation::create(system, core, session, *graphicsContext);

    engine::InputManager inputManager;
    xr::openxr::InputManager inputManagerXr(core, sessionEventManager, fileLoader);
    auto actionSet = inputManagerXr.createActionSet("actionset", "actionset");
    // Click with either hand, on both controllers
    using enum xr::SubactionPath;
    xr::Action<bool> click = inputManagerXr.createAction<bool>(actionSet, "click", "Click", {
        {"simple_controller",       {{"select_click",  HAND_LEFT}, {"select_click",  HAND_RIGHT}}},
        {"oculus_touch_controller", {{"trigger_value", HAND_LEFT}, {"trigger_value", HAND_RIGHT}}}});

    // Eye gaze: no hand
    xr::Action<xr::Pose> gaze = inputManagerXr.createAction<xr::Pose>(actionSet, "gaze", "Eye gaze", {
        {"eye_gaze_interaction", {{"gaze_pose"}}}});
    inputManagerXr.attachActionSetsToSession();
    inputManagerXr.activateActionSet(actionSet);
    inputManager.setXrInputManager(inputManagerXr);

    xr::openxr::SpaceManager spaceManager(core, session);
    constexpr xr::Pose identity{.position = {0.0f, 0.0f, 0.0f}, .orientation = {0.0f, 0.0f, 0.0f, 1.0f}};
    auto gazeSpace = spaceManager.createActionSpace(gaze.getRef(), identity);
    auto baseSpace = spaceManager.createReferenceSpace(xr::ReferenceSpaceType::LOCAL, identity);

    std::unique_ptr<graphics::RenderingContext> renderingContext = graphicsContext->createRenderingContext(system, presentation->getPresentationGraphicsCommunicationLayer());
    engine::FrameComposerXr frameComposer(*presentation, presentation->getPresentationGraphicsCommunicationLayer(), inputManager, gaze, gazeSpace, baseSpace);
    engine::Simulation simulation(window, sessionEventManager, *renderingContext, *presentation, frameComposer, inputManager);
    simulation.run();
  } catch (const std::exception &ex) {
    spdlog::error(ex.what());
  } catch (...) {
    spdlog::error("Unknown Error");
  }
}
