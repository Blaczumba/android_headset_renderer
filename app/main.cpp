#include <android_native_app_glue.h>

#include <spdlog/sinks/android_sink.h>
#include <spdlog/spdlog.h>
#include <jni.h>

#include "openxr_wrapper/presentation/presentation.h"
#include "openxr_wrapper/platform/android_platform.h"
#include "openxr_wrapper/graphics_plugin/graphics_plugin_factory.h"
#include "openxr_wrapper/session/session.h"
#include "openxr_wrapper/platform/events_manager.h"
#include "openxr_wrapper/input_manager/input_manager.h"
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
    android_logger->set_level(spdlog::level::info);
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

    xrw::AndroidPlatform platform(app);
    xrw::Core core = xrw::Core::create(platform);
    auto graphicsPlugin = xrw::createGraphicsPlugin(core.getXrInstance(), core.getXrSystemId());
    xrw::Session session = xrw::Session::create(core.getXrInstance(), core.getXrSystemId(), graphicsPlugin->getBinding());

    platform::EventsManagerAndroid eventsManager(*app);
    xrw::EventsManager sessionEventManager(core, session, eventsManager);
    eventsManager.setTimeoutPredicate([&]{
      return !sessionEventManager.isSessionRunning() && !appState.resumed && !window.shouldClose();
    });

    std::unique_ptr<xrw::Presentation> presentation = xrw::Presentation::create(system, core, session, sessionEventManager, *graphicsPlugin);

    engine::InputManager inputManager;
    xrw::InputManager inputManagerXr(core, sessionEventManager);
    inputManager.setXrInputManager(inputManagerXr);
    std::unique_ptr<common::GraphicsContext> graphicsContext = graphicsPlugin->createGraphicsContext(system, presentation->getPresentationGraphicsCommunicationLayer());
    engine::FrameComposerXr frameComposer(*presentation);
    engine::Simulation simulation(window, sessionEventManager, graphicsPlugin->createGraphicsContext(system, presentation->getPresentationGraphicsCommunicationLayer()), *presentation, frameComposer, inputManager);
    simulation.run();
  } catch (const std::exception &ex) {
    spdlog::error(ex.what());
  } catch (...) {
    spdlog::error("Unknown Error");
  }
}
