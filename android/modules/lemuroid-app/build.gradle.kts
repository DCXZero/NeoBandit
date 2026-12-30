plugins {
    id("com.android.application")
    id("com.google.devtools.ksp")
    id("kotlinx-serialization")
    id("androidx.baselineprofile")
    id("org.jetbrains.kotlin.plugin.compose")
}

val aboutFiles: File =
    layout.buildDirectory
        .dir("aboutFiles")
        .get()
        .asFile

android {
    defaultConfig {
        // NeoBandit: versionCode = major * 10000 + minor * 100 + patch (1.1.0 -> 10100); each
        // version has its changelog in fastlane/metadata/android/en-US/changelogs/<versionCode>.txt.
        versionCode = 10200
        versionName = "1.2.0"
        applicationId = "app.dcxzero.lemuroids"
    }
    flavorDimensions += listOf("opensource", "cores")

    if (usePlayDynamicFeatures()) {
        println("Building Google Play version. Bundling dynamic features.")
        dynamicFeatures.addAll(PlayCores.moduleNames(rootDir).map { ":$it" })
    }

    // Since some dependencies are closed source we make a completely free as in free speech variant.

    productFlavors {

        create("free") {
            dimension = "opensource"
        }

        create("play") {
            dimension = "opensource"
        }

        // NeoBandit: most cores ship in the app (lemuroid-included-cores); the big ones are downloaded on
        // demand (Google Play modules, or the "cores" branch on GitHub).
        create("dynamic") {
            dimension = "cores"
        }
    }

    // NeoBandit: the GitHub APKs are split by processor type after the build, by
    // scripts/split-apk-by-abi.sh (Gradle's ABI splits don't work with the Play core modules).

    packagingOptions {
        jniLibs {
            // Stripping created some issues with some libretro cores such as ppsspp
            keepDebugSymbols += setOf("*/*/*_libretro_android.so")
            // NeoBandit: libraries stay uncompressed in the APK and load from there (NativeLibraries),
            // instead of also being unpacked: one copy on the device instead of two.
            useLegacyPackaging = false
        }
        resources {
            excludes += setOf("META-INF/DEPENDENCIES", "META-INF/library_release.kotlin_module", "META-INF/INDEX.LIST")
        }
    }

    signingConfigs {
        maybeCreate("debug").apply {
            storeFile = file("debug.keystore")
        }

        // NeoBandit: the release key is never stored in git. Its location and passwords come from
        // environment variables (CI secrets) or ~/.gradle/gradle.properties:
        // LEMUROIDS_KEYSTORE, LEMUROIDS_KEYSTORE_PASSWORD, LEMUROIDS_KEY_ALIAS, LEMUROIDS_KEY_PASSWORD.
        // Without them, release builds are signed with the debug key (fine for local testing only).
        val releaseKeystore = releaseSigning("LEMUROIDS_KEYSTORE")
        maybeCreate("release").apply {
            if (releaseKeystore != null) {
                storeFile = file(releaseKeystore)
                storePassword = releaseSigning("LEMUROIDS_KEYSTORE_PASSWORD")
                keyAlias = releaseSigning("LEMUROIDS_KEY_ALIAS")
                keyPassword = releaseSigning("LEMUROIDS_KEY_PASSWORD")
            } else {
                initWith(getByName("debug"))
            }
        }
    }

    buildTypes {
        getByName("release") {
            isMinifyEnabled = true
            isShrinkResources = true
            signingConfig = signingConfigs["release"]
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            resValue("string", "lemuroid_name", "NeoBandit")
        }
        getByName("debug") {
            applicationIdSuffix = ".debug"
            versionNameSuffix = "-DEBUG"
            resValue("string", "lemuroid_name", "NeoBandit Debug")
            // NeoBandit: -PdebugOptimized builds it with the release's code optimization (R8, not
            // debuggable), to test how the Play build performs before releasing.
            if (project.hasProperty("debugOptimized")) {
                isMinifyEnabled = true
                isShrinkResources = true
                isDebuggable = false
                proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            }
        }
    }

    // NeoBandit: no Google-encrypted dependency list in the APK (IzzyOnDroid flags it as an unknown
    // blob); the Play bundle keeps it, since Play uses it for dependency warnings.
    dependenciesInfo {
        includeInApk = false
        includeInBundle = true
    }

    // NeoBandit: lists the app's languages so Android 13+ offers a per-app language
    // (Settings > Apps > NeoBandit > Language, also linked from the app's Settings).
    androidResources {
        generateLocaleConfig = true
    }

    lint {
        disable += setOf("MissingTranslation", "ExtraTranslation", "EnsureInitializerMetadata")
    }

    buildFeatures {
        compose = true
        buildConfig = true
        resValues = true
    }

    namespace = "com.swordfish.lemuroid"

    // NeoBandit: the credits and licenses that the app shows: the same files as in the desktop app.
    sourceSets["main"].assets.srcDir(aboutFiles)
}

val copyAboutFiles by tasks.registering(Copy::class) {
    val repo = rootProject.file("..")
    from(
        repo.resolve("COPYING"),
        repo.resolve("desktop/resources/credits.tsv"),
        repo.resolve("desktop/THIRD-PARTY-LICENSES.txt"),
    )
    into(aboutFiles.resolve("about"))
}
tasks.named("preBuild") { dependsOn(copyAboutFiles) }

dependencies {
    implementation(project(":retrograde-util"))
    implementation(project(":retrograde-app-shared"))
    implementation(project(":lemuroid-metadata-libretro-db"))
    implementation(project(":lemuroid-touchinput"))

    "baselineProfile"(project(":baselineprofile"))
    implementation(deps.libs.androidx.profileInstaller)

    // NeoBandit: the most popular cores ship with the app; the rest download on demand.
    implementation(project(":lemuroid-included-cores"))

    "freeImplementation"(project(":lemuroid-app-ext-free"))
    "playImplementation"(project(":lemuroid-app-ext-play"))

    implementation(deps.libs.androidx.navigation.compose)
    implementation(deps.libs.material)
    implementation(deps.libs.coil.coil)
    implementation(deps.libs.coil.coilCompose)
    implementation(deps.libs.androidx.appcompat.constraintLayout)
    implementation(deps.libs.androidx.activity.activity)
    implementation(deps.libs.androidx.activity.activityKtx)
    implementation(deps.libs.androidx.activity.compose)
    implementation(deps.libs.androidx.appcompat.appcompat)
    implementation(deps.libs.androidx.preferences.preferencesKtx)
    implementation(deps.libs.arch.work.runtime)
    implementation(deps.libs.arch.work.runtimeKtx)
    implementation(deps.libs.androidx.lifecycle.commonJava8)

    implementation(deps.libs.androidx.paging.common)
    implementation(deps.libs.androidx.paging.runtime)
    implementation(deps.libs.androidx.room.common)
    implementation(deps.libs.androidx.room.runtime)
    implementation(deps.libs.androidx.room.ktx)
    implementation(deps.libs.dagger.android.core)
    implementation(deps.libs.dagger.android.support)
    implementation(deps.libs.dagger.core)
    implementation(deps.libs.kotlinxCoroutinesAndroid)
    implementation(deps.libs.okHttp3)
    implementation(deps.libs.retrofit)
    implementation(deps.libs.flowPreferences)
    // WorkManager's ListenableFuture: the Play build's Google libraries otherwise leave only an empty stub.
    implementation(deps.libs.guava)
    implementation(deps.libs.androidx.leanback.tvProvider)
    implementation(deps.libs.startup)
    implementation(deps.libs.kotlin.serialization)
    implementation(deps.libs.kotlin.serializationJson)

    implementation(platform(deps.libs.androidx.compose.composeBom))
    implementation(deps.libs.androidx.compose.material3)
    implementation(deps.libs.androidx.leanback.tvMaterial)
    debugImplementation(deps.libs.androidx.compose.tooling)
    implementation(deps.libs.androidx.compose.toolingPreview)
    implementation(deps.libs.androidx.compose.extendedIcons)
    implementation(deps.libs.androidx.compose.accompanist.drawablePainter)
    implementation(deps.libs.androidx.paging.compose)
    implementation(deps.libs.androidx.lifecycle.viewModelCompose)

    implementation(deps.libs.composeSettings.uiTiles)
    implementation(deps.libs.composeSettings.uiTilesExtended)
    implementation(deps.libs.composeSettings.memoryStorage)

    implementation(project(":libretrodroid"))

    // Uncomment this when using a local aar file.
    // implementation(fileTree(mapOf("dir" to "libs", "include" to listOf("*.jar", "*.aar"))))

    ksp(deps.libs.dagger.android.processor)
    ksp(deps.libs.dagger.compiler)
}

fun releaseSigning(name: String): String? = System.getenv(name) ?: findProperty(name) as String?

fun usePlayDynamicFeatures(): Boolean {
    val task = gradle.startParameter.taskRequests.toString()
    return task.contains("Play") && task.contains("Dynamic")
}
