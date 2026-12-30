/*
 *     Copyright (C) 2021  Filippo Scognamiglio
 *
 *     This program is free software: you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation, either version 3 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <jni.h>

#include <memory>
#include <string>
#include <vector>
#include <unordered_set>
#include <mutex>
#include <optional>

#include "libretrodroid.h"
#include "vfs/vfs.h"
#include "vulkanscreen.h"
#include "log.h"
#include "core.h"
#include "audio.h"
#include "video.h"
#include "fpssync.h"
#include "input.h"
#include "rumble.h"
#include "shadermanager.h"
#include "utils/javautils.h"
#include "errorcodes.h"
#include "environment.h"
#include "utils/jnistring.h"
#include "gamefiles.h"
#include "keycodes.h"

#include <android/input.h>

namespace libretrodroid {

/** A Java array's bytes, given back also when what reads them throws. */
struct JavaBytes {
    JavaBytes(JNIEnv* env, jbyteArray array)
        : data(env->GetByteArrayElements(array, nullptr)), size(env->GetArrayLength(array)), env(env), array(array) {
        if (data == nullptr) throw std::bad_alloc();
    }
    ~JavaBytes() { env->ReleaseByteArrayElements(array, data, JNI_ABORT); }
    JavaBytes(const JavaBytes&) = delete;
    JavaBytes& operator=(const JavaBytes&) = delete;

    jbyte* const data;
    const jsize size;

private:
    JNIEnv* const env;
    const jbyteArray array;
};

extern "C" {
#include "utils/utils.h"
#include "libretro.h"
#include "utils/libretrodroidexception.h"
}

extern "C" {

JNIEXPORT jint JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_availableDisks(
    JNIEnv* env,
    jclass obj
) {
    return LibretroDroid::getInstance().availableDisks();
}

JNIEXPORT jint JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_currentDisk(
    JNIEnv* env,
    jclass obj
) {
    return LibretroDroid::getInstance().currentDisk();
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_changeDisk(
    JNIEnv* env,
    jclass obj,
    jint index
) {
    return LibretroDroid::getInstance().changeDisk(index);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_updateVariable(
    JNIEnv* env,
    jclass obj,
    jobject variable
) {
    Variable v = JavaUtils::variableFromJava(env, variable);
    Environment::getInstance().updateVariable(v.key, v.value);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setUsername(
    JNIEnv* env,
    jclass obj,
    jstring username
) {
    auto value = JniString(env, username);
    Environment::getInstance().setUsername(value.stdString());
}

JNIEXPORT jobjectArray JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_getVariables(
    JNIEnv* env,
    jclass obj
) {
    jclass variableClass = env->FindClass("com/swordfish/libretrodroid/Variable");
    jmethodID variableMethodID = env->GetMethodID(variableClass, "<init>", "()V");

    auto variables = Environment::getInstance().getVariables();
    jobjectArray result = env->NewObjectArray(static_cast<jsize>(variables.size()), variableClass, nullptr);
    if (result == nullptr) return nullptr;

    for (int i = 0; i < variables.size(); i++) {
        jobject jVariable = env->NewObject(variableClass, variableMethodID);

        jfieldID jKeyField = env->GetFieldID(variableClass, "key", "Ljava/lang/String;");
        jfieldID jValueField = env->GetFieldID(variableClass, "value", "Ljava/lang/String;");
        jfieldID jDescriptionField = env->GetFieldID(
            variableClass,
            "description",
            "Ljava/lang/String;"
        );

        // NeoBandit: local references freed as they're used: cores with hundreds of options went
        // past the local reference limit (a crash on older Android).
        jstring jKey = env->NewStringUTF(variables[i].key.data());
        jstring jValue = env->NewStringUTF(variables[i].value.data());
        jstring jDescription = env->NewStringUTF(variables[i].description.data());
        env->SetObjectField(jVariable, jKeyField, jKey);
        env->SetObjectField(jVariable, jValueField, jValue);
        env->SetObjectField(jVariable, jDescriptionField, jDescription);

        env->SetObjectArrayElement(result, i, jVariable);
        env->DeleteLocalRef(jKey);
        env->DeleteLocalRef(jValue);
        env->DeleteLocalRef(jDescription);
        env->DeleteLocalRef(jVariable);
    }
    return result;
}

JNIEXPORT jobjectArray JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_getControllers(
    JNIEnv* env,
    jclass obj
) {
    jclass variableClass = env->FindClass("[Lcom/swordfish/libretrodroid/Controller;");

    auto controllers = Environment::getInstance().getControllers();
    jobjectArray result = env->NewObjectArray(static_cast<jsize>(controllers.size()), variableClass, nullptr);
    if (result == nullptr) return nullptr;

    for (int i = 0; i < controllers.size(); i++) {
        jclass variableClass2 = env->FindClass("com/swordfish/libretrodroid/Controller");
        jobjectArray controllerArray = env->NewObjectArray(
            controllers[i].size(),
            variableClass2,
            nullptr
        );
        if (controllerArray == nullptr) return nullptr;
        jmethodID variableMethodID = env->GetMethodID(variableClass2, "<init>", "()V");

        for (int j = 0; j < controllers[i].size(); j++) {
            jobject jController = env->NewObject(variableClass2, variableMethodID);

            jfieldID jIdField = env->GetFieldID(variableClass2, "id", "I");
            jfieldID jDescriptionField = env->GetFieldID(
                variableClass2,
                "description",
                "Ljava/lang/String;"
            );

            env->SetIntField(jController, jIdField, (int) controllers[i][j].id);
            jstring jDescription = env->NewStringUTF(controllers[i][j].description.data());
            env->SetObjectField(jController, jDescriptionField, jDescription);

            env->SetObjectArrayElement(controllerArray, j, jController);
            env->DeleteLocalRef(jDescription);
            env->DeleteLocalRef(jController);
        }

        env->SetObjectArrayElement(result, i, controllerArray);
        env->DeleteLocalRef(controllerArray);
        env->DeleteLocalRef(variableClass2);
    }
    return result;
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setControllerType(
    JNIEnv* env,
    jclass obj,
    jint port,
    jint type
) {
    LibretroDroid::getInstance().setControllerType(port, type);
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_unserializeState(
    JNIEnv* env,
    jclass obj,
    jbyteArray state
) {
    try {
        const JavaBytes bytes(env, state);
        bool result = LibretroDroid::getInstance().unserializeState(bytes.data, bytes.size);

        return result ? JNI_TRUE : JNI_FALSE;

    } catch (std::exception &exception) {
        LOGE("Error in unserializeState: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_SERIALIZATION);
        return JNI_FALSE;
    }
}

JNIEXPORT jbyteArray JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_serializeState(
    JNIEnv* env,
    jclass obj
) {
    try {
        auto [data, size] = LibretroDroid::getInstance().serializeState();
        std::unique_ptr<int8_t[]> owned(data);

        // NeoBandit: a big state may not fit in Java's memory: an error, not a crash.
        jbyteArray result = env->NewByteArray(static_cast<jsize>(size));
        if (result == nullptr) throw std::bad_alloc();
        env->SetByteArrayRegion(result, 0, size, owned.get());

        return result;

    } catch (std::exception &exception) {
        LOGE("Error in serializeState: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_SERIALIZATION);
    }

    return nullptr;
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setCheat(
    JNIEnv* env,
    jclass obj,
    jint index,
    jboolean enabled,
    jstring code
) {
    try {
        auto codeString = JniString(env, code);
        LibretroDroid::getInstance().setCheat(index, enabled, codeString.stdString());
    } catch (std::exception &exception) {
        LOGE("Error in setCheat: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_CHEAT);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setCheats(
    JNIEnv* env,
    jclass obj,
    jobjectArray codes
) {
    try {
        std::vector<std::string> list;
        jsize count = codes != nullptr ? env->GetArrayLength(codes) : 0;
        for (jsize i = 0; i < count; i++) {
            auto code = static_cast<jstring>(env->GetObjectArrayElement(codes, i));
            if (code != nullptr) {
                list.push_back(JniString(env, code).stdString());
                env->DeleteLocalRef(code);
            }
        }
        LibretroDroid::getInstance().setCheats(list);
    } catch (std::exception &exception) {
        LOGE("Error in setCheats: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_CHEAT);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_resetCheat(
    JNIEnv* env,
    jclass obj
) {
    try {
        LibretroDroid::getInstance().resetCheat();
    } catch (std::exception &exception) {
        LOGE("Error in resetCheat: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_CHEAT);
    }
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_unserializeSRAM(
    JNIEnv* env,
    jclass obj,
    jbyteArray sram
) {
    try {
        const JavaBytes bytes(env, sram);
        bool loaded = LibretroDroid::getInstance().unserializeSRAM(bytes.data, bytes.size);
        return loaded ? JNI_TRUE : JNI_FALSE;

    } catch (std::exception &exception) {
        LOGE("Error in unserializeSRAM: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_SERIALIZATION);
        return JNI_FALSE;
    }
}

JNIEXPORT jbyteArray JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_serializeSRAM(
    JNIEnv* env,
    jclass obj
) {
    try {
        auto [data, size] = LibretroDroid::getInstance().serializeSRAM();
        std::unique_ptr<int8_t[]> owned(data);

        // NeoBandit: a big state may not fit in Java's memory: an error, not a crash.
        jbyteArray result = env->NewByteArray(static_cast<jsize>(size));
        if (result == nullptr) throw std::bad_alloc();
        env->SetByteArrayRegion(result, 0, size, (jbyte *) owned.get());

        return result;

    } catch (std::exception &exception) {
        LOGE("Error in serializeSRAM: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_SERIALIZATION);
    }

    return nullptr;
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_reset(
    JNIEnv* env,
    jclass obj
) {
    try {
        LibretroDroid::getInstance().reset();
    } catch (std::exception &exception) {
        LOGE("Error in clear: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_GENERIC);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_onSurfaceChanged(
    JNIEnv* env,
    jclass obj,
    jint width,
    jint height
) {
    try {
        LibretroDroid::getInstance().onSurfaceChanged(width, height);
    } catch (std::exception &exception) {
        // NeoBandit: a C++ exception reaching Java's frame would end the app with no message.
        LOGE("Error in onSurfaceChanged: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_GENERIC);
    }
}

JNIEXPORT jstring JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_findVulkan(
    JNIEnv* env,
    jclass obj,
    jboolean onlyGood
) {
    const auto driver = vulkanscreen::findDriver(onlyGood);
    return driver.empty() ? nullptr : env->NewStringUTF(driver.c_str());
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_useVulkan(
    JNIEnv* env,
    jclass obj,
    jboolean use
) {
    LibretroDroid::getInstance().useVulkan(use ? vulkanscreen::window() : nullptr);
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_drawsWithVulkan(
    JNIEnv* env,
    jclass obj
) {
    return LibretroDroid::getInstance().drawsWithVulkan();
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setVulkanSurface(
    JNIEnv* env,
    jclass obj,
    jobject surface
) {
    // What draws on the old one goes before it, and the new one is there before anything draws on it.
    if (surface == nullptr) LibretroDroid::getInstance().setWindow(false);
    vulkanscreen::setSurface(env, surface);
    if (surface != nullptr) LibretroDroid::getInstance().setWindow(true);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_onSurfaceCreated(
    JNIEnv* env,
    jclass obj
) {
    try {
        LibretroDroid::getInstance().onSurfaceCreated();
    } catch (std::exception &exception) {
        // NeoBandit: a C++ exception reaching Java's frame would end the app with no message.
        LOGE("Error in onSurfaceCreated: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_GENERIC);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_onMotionEvent(
    JNIEnv* env,
    jclass obj,
    jint port,
    jint source,
    jfloat xAxis,
    jfloat yAxis
) {
    LibretroDroid::getInstance().onMotionEvent(port, source, xAxis, yAxis);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_onTouchEvent(
    JNIEnv* env,
    jclass obj,
    jfloat xAxis,
    jfloat yAxis
) {
    LibretroDroid::getInstance().onTouchEvent(xAxis, yAxis);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setTouchPad(
    JNIEnv* env,
    jclass obj,
    jint buttons,
    jfloat leftX,
    jfloat leftY,
    jfloat rightX,
    jfloat rightY
) {
    LibretroDroid::getInstance().setTouchPad(static_cast<uint32_t>(buttons), leftX, leftY, rightX, rightY);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_onKeyboardEvent(
    JNIEnv* env,
    jclass obj,
    jboolean down,
    jint keycode,
    jint character
) {
    LibretroDroid::getInstance().onKeyboardEvent(down, keycode, character);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_onKeyEvent(
    JNIEnv* env,
    jclass obj,
    jint port,
    jint action,
    jint keyCode
) {
    int retroId = androidKeyCodeToRetroId(keyCode);
    if (retroId < 0 || port < 0) return;
    if (action == AKEY_EVENT_ACTION_DOWN) {
        LibretroDroid::getInstance().onButton(port, retroId, true);
    } else if (action == AKEY_EVENT_ACTION_UP) {
        LibretroDroid::getInstance().onButton(port, retroId, false);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_create(
    JNIEnv* env,
    jclass obj,
    jint GLESVersion,
    jstring soFilePath,
    jstring systemDir,
    jstring savesDir,
    jobjectArray jVariables,
    jobject shaderConfig,
    jfloat refreshRate,
    jboolean preferLowLatencyAudio,
    jboolean enableVirtualFileSystem,
    jboolean enableMicrophone,
    jboolean skipDuplicateFrames,
    jobject immersiveMode,
    jstring language
) {
    try {
        auto corePath = JniString(env, soFilePath);
        auto deviceLanguage = JniString(env, language);
        auto systemDirectory = JniString(env, systemDir);
        auto savesDirectory = JniString(env, savesDir);

        std::vector<Variable> variables;
        int size = env->GetArrayLength(jVariables);
        for (int i = 0; i < size; i++) {
            auto jVariable = (jobject) env->GetObjectArrayElement(jVariables, i);
            auto variable = JavaUtils::variableFromJava(env, jVariable);
            variables.push_back(variable);
            env->DeleteLocalRef(jVariable);
        }

        std::optional<ImmersiveMode::Config> parsedConfig = std::nullopt;
        if (immersiveMode != nullptr) {
            jclass configClass = env->GetObjectClass(immersiveMode);
            jfieldID downscaledWidthField = env->GetFieldID(configClass, "downscaledWidth", "I");
            jfieldID downscaledHeightField = env->GetFieldID(configClass, "downscaledHeight", "I");
            jfieldID blurMaskSizeField = env->GetFieldID(configClass, "blurMaskSize", "I");
            jfieldID blurBrightnessField = env->GetFieldID(configClass, "blurBrightness", "F");
            jfieldID blurSkipUpdateField = env->GetFieldID(configClass, "blurSkipUpdate", "I");
            jfieldID blendFactorField = env->GetFieldID(configClass, "blendFactor", "F");

            ImmersiveMode::Config config {};
            config.downscaledWidth = env->GetIntField(immersiveMode, downscaledWidthField);
            config.downscaledHeight = env->GetIntField(immersiveMode, downscaledHeightField);
            config.blurMaskSize = env->GetIntField(immersiveMode, blurMaskSizeField);
            config.blurBrightness = env->GetFloatField(immersiveMode, blurBrightnessField);
            config.blurSkipUpdate = env->GetIntField(immersiveMode, blurSkipUpdateField);
            config.blendFactor = env->GetFloatField(immersiveMode, blendFactorField);
            parsedConfig = config;
        }

        LibretroDroid::getInstance().create(
            GLESVersion,
            corePath.stdString(),
            systemDirectory.stdString(),
            savesDirectory.stdString(),
            variables,
            JavaUtils::shaderFromJava(env, shaderConfig),
            refreshRate,
            preferLowLatencyAudio,
            enableVirtualFileSystem,
            enableMicrophone,
            skipDuplicateFrames,
            parsedConfig,
            deviceLanguage.stdString()
        );

    } catch (libretrodroid::LibretroDroidError& exception) {
        LOGE("Error in create: %s", exception.what());
        JavaUtils::throwRetroException(env, exception.getErrorCode());
    } catch (std::exception &exception) {
        LOGE("Error in create: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_LOAD_LIBRARY);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_loadGameFromPath(
    JNIEnv* env,
    jclass obj,
    jstring gameFilePath
) {
    auto gamePath = JniString(env, gameFilePath);

    try {
        LibretroDroid::getInstance().loadGameFromPath(gamePath.stdString());
    } catch (std::exception &exception) {
        LOGE("Error in loadGameFromPath: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_LOAD_GAME);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_loadGameFromBytes(
    JNIEnv* env,
    jclass obj,
    jbyteArray gameFileBytes
) {
    try {
        size_t size = env->GetArrayLength(gameFileBytes);
        // NeoBandit: the core may read the game from this memory while it runs: kept until the
        // game is unloaded (it was never freed), and freed at once if loading fails.
        std::unique_ptr<int8_t[]> data(new int8_t[size]);
        env->GetByteArrayRegion(gameFileBytes, 0, size, data.get());
        // One step for whoever unloads the core meanwhile.
        auto loading = LibretroDroid::getInstance().lockLoading();
        LibretroDroid::getInstance().loadGameFromBytes(data.get(), size);
        LibretroDroid::getInstance().keepGameBytes(std::move(data));
    } catch (std::exception &exception) {
        LOGE("Error in loadGameFromBytes: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_LOAD_GAME);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_loadGameFromVirtualFiles(
        JNIEnv* env,
        jclass obj,
        jobject virtualFileList,
        jstring linkDirectory,
        jstring archiveEntry,
        jstring contentUri,
        jboolean useVirtualFileSystem
) {

    try {
        jmethodID getVirtualFileMethodID = env->GetMethodID(
                env->FindClass("com/swordfish/libretrodroid/DetachedVirtualFile"),
                "getVirtualPath",
                "()Ljava/lang/String;"
        );
        jmethodID getFileDescriptorMethodID = env->GetMethodID(
                env->FindClass("com/swordfish/libretrodroid/DetachedVirtualFile"),
                "getFileDescriptor",
                "()I"
        );

        std::vector<VFSFile> virtualFiles;

        JavaUtils::forEachOnJavaIterable(env, virtualFileList, [&](jobject item) {
            JniString virtualFileName(env,(jstring) env->CallObjectMethod(
                item,
                getVirtualFileMethodID
            ));

            int fileDescriptor = env->CallIntMethod(item, getFileDescriptorMethodID);
            virtualFiles.emplace_back(virtualFileName.stdString(), fileDescriptor);
        });

        JniString linkDirectoryPath(env, linkDirectory);
        std::string entryName = archiveEntry != nullptr ? JniString(env, archiveEntry).stdString() : "";
        std::string gameUri = contentUri != nullptr ? JniString(env, contentUri).stdString() : "";
        GameFiles::load(
            std::move(virtualFiles),
            linkDirectoryPath.stdString(),
            entryName,
            gameUri,
            useVirtualFileSystem
        );
    } catch (std::exception &exception) {
        LOGE("Error in loadGameFromDescriptors: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_LOAD_GAME);
    }
}

JNIEXPORT jboolean JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_initSaf(
    JNIEnv* env,
    jclass obj,
    jobject context
) {
    return VFS::initializeSaf(env, context) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_destroy(
    JNIEnv* env,
    jclass obj
) {
    try {
        LibretroDroid::getInstance().destroy();
    } catch (std::exception &exception) {
        LOGE("Error in destroy: %s", exception.what());
        GameFiles::release();
        JavaUtils::throwRetroException(env, ERROR_GENERIC);
        return;
    }
    GameFiles::release();
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_resume(
    JNIEnv* env,
    jclass obj
) {
    try {
        LibretroDroid::getInstance().resume();
    } catch (std::exception &exception) {
        LOGE("Error in resume: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_GENERIC);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_pause(
    JNIEnv* env,
    jclass obj
) {
    try {
        LibretroDroid::getInstance().pause();
    } catch (std::exception &exception) {
        LOGE("Error in pause: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_GENERIC);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_step(
    JNIEnv* env,
    jclass obj,
    jobject glRetroView
) {
    try {
        LibretroDroid::getInstance().step();
        if (!LibretroDroid::getInstance().present()) throw std::runtime_error("The graphics card's driver crashed");
    } catch (std::exception &exception) {
        // NeoBandit: a C++ exception reaching Java's frame would end the app with no message.
        LOGE("Error in step: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_GENERIC);
        return;
    }

    if (LibretroDroid::getInstance().requiresVideoRefresh()) {
        LibretroDroid::getInstance().clearRequiresVideoRefresh();
        jclass cls = env->GetObjectClass(glRetroView);
        jmethodID requestAspectRatioUpdate = env->GetMethodID(cls, "refreshAspectRatio", "()V");
        env->CallVoidMethod(glRetroView, requestAspectRatioUpdate);
        env->DeleteLocalRef(cls);
    }

    if (LibretroDroid::getInstance().isRumbleEnabled()) {
        jclass cls = nullptr;
        jmethodID sendRumbleStrengthMethodID = nullptr;
        LibretroDroid::getInstance().handleRumbleUpdates([&](int port, float weak, float strong) {
            if (cls == nullptr) {
                cls = env->GetObjectClass(glRetroView);
                sendRumbleStrengthMethodID = env->GetMethodID(cls, "sendRumbleEvent", "(IFF)V");
            }
            env->CallVoidMethod(glRetroView, sendRumbleStrengthMethodID, port, weak, strong);
        });
        if (cls != nullptr) env->DeleteLocalRef(cls);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setRumbleEnabled(
    JNIEnv* env,
    jclass obj,
    jboolean enabled
) {
    LibretroDroid::getInstance().setRumbleEnabled(enabled);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setFrameSpeed(
    JNIEnv* env,
    jclass obj,
    jint speed
) {
    LibretroDroid::getInstance().setFrameSpeed(speed);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setHalfFrameRate(
    JNIEnv* env,
    jclass obj,
    jboolean enabled
) {
    LibretroDroid::getInstance().setHalfFrameRate(enabled);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setScreenRefreshRate(
    JNIEnv* env,
    jclass obj,
    jfloat refreshRate
) {
    LibretroDroid::getInstance().setScreenRefreshRate(refreshRate);
}

JNIEXPORT jlongArray JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_getFrameCounters(
    JNIEnv* env,
    jclass obj
) {
    uint32_t emulated = 0;
    uint32_t pictures = 0;
    double fps = 0.0;
    LibretroDroid::getInstance().getFrameCounters(&emulated, &pictures, &fps);
    // Third value: the core's normal framerate in thousandths (60.0988 fps -> 60099).
    jlong values[3] = {
        static_cast<jlong>(emulated),
        static_cast<jlong>(pictures),
        static_cast<jlong>(fps * 1000.0 + 0.5),
    };
    jlongArray result = env->NewLongArray(3);
    if (result == nullptr) return nullptr;
    env->SetLongArrayRegion(result, 0, 3, values);
    return result;
}

JNIEXPORT jintArray JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_getJoypadButtons(
    JNIEnv* env,
    jclass obj
) {
    const auto& buttons = Environment::getInstance().getJoypadButtons();
    std::vector<jint> values(buttons.begin(), buttons.end());
    jintArray result = env->NewIntArray(static_cast<jsize>(values.size()));
    if (result == nullptr) return nullptr;
    env->SetIntArrayRegion(result, 0, static_cast<jsize>(values.size()), values.data());
    return result;
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setAudioVolume(
    JNIEnv* env,
    jclass obj,
    jfloat volume
) {
    LibretroDroid::getInstance().setAudioVolume(volume);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setAudioEnabled(
    JNIEnv* env,
    jclass obj,
    jboolean enabled
) {
    LibretroDroid::getInstance().setAudioEnabled(enabled);
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setShaderConfig(
    JNIEnv* env,
    jclass obj,
    jobject shaderConfig
) {
    try {
        LibretroDroid::getInstance().setShaderConfig(JavaUtils::shaderFromJava(env, shaderConfig));
    } catch (std::exception &exception) {
        // NeoBandit: a C++ exception reaching Java's frame would end the app with no message.
        LOGE("Error in setShaderConfig: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_GENERIC);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setViewport(
    JNIEnv* env,
    jclass obj,
    jfloat x,
    jfloat y,
    jfloat width,
    jfloat height
) {
    try {
        LibretroDroid::getInstance().setViewport(Rect(x, y, width, height));
    } catch (std::exception &exception) {
        // NeoBandit: a C++ exception reaching Java's frame would end the app with no message.
        LOGE("Error in setViewport: %s", exception.what());
        JavaUtils::throwRetroException(env, ERROR_GENERIC);
    }
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_setViewportAlignment(
        JNIEnv* env,
        jclass obj,
        jint viewportAlignment
) {
    LibretroDroid::getInstance().setViewportAlignment(viewportAlignment);
}

// NeoBandit: where the picture is on screen: left, top, right and bottom, from 0 to 1.
JNIEXPORT jfloatArray JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_getPictureBounds(
    JNIEnv* env,
    jclass obj
) {
    const auto bounds = LibretroDroid::getInstance().getPictureBounds();
    const jfloat places[] = {(bounds.left + 1) / 2, (bounds.top + 1) / 2, (bounds.right + 1) / 2, (bounds.bottom + 1) / 2};
    jfloatArray result = env->NewFloatArray(4);
    if (result != nullptr) env->SetFloatArrayRegion(result, 0, 4, places);
    return result;
}

// NeoBandit: the shape of the picture on screen (width / height).
JNIEXPORT jfloat JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_getDisplayAspectRatio(
    JNIEnv* env,
    jclass obj
) {
    return LibretroDroid::getInstance().getDisplayAspectRatio();
}

JNIEXPORT void JNICALL Java_com_swordfish_libretrodroid_LibretroDroid_refreshAspectRatio(
    JNIEnv* env,
    jclass obj
) {
    LibretroDroid::getInstance().refreshAspectRatio();
}

}

}
