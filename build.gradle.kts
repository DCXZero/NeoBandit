buildscript {
    repositories {
        google()
        mavenCentral()
    }
    dependencies {
        classpath(deps.plugins.android)
        classpath(deps.plugins.navigationSafeArgs)
        classpath(deps.plugins.kotlinGradlePlugin)
    }
}

plugins {
    id("org.jetbrains.kotlin.jvm") version deps.versions.kotlin
    id("com.github.ben-manes.versions") version "0.67.0"
    id("org.jetbrains.kotlin.plugin.serialization") version deps.versions.kotlin apply false
    id("org.jlleitschuh.gradle.ktlint") version "15.0.0"
    id("com.android.test") version "9.5.3" apply false
    id("androidx.baselineprofile") version "1.5.0" apply false
    id("com.android.application") version "9.5.3" apply false
    id("org.jetbrains.kotlin.plugin.compose") version deps.versions.kotlin apply false
    id("com.google.devtools.ksp") version deps.versions.ksp apply false
}

allprojects {
    // NeoBandit: ktlint 1.8 runs on Kotlin 2.2.21. Kotlin's Gradle plugin aligns every Kotlin
    // artifact to the project's Kotlin version, which would give ktlint a compiler it can't use.
    plugins.withId("org.jlleitschuh.gradle.ktlint") {
        extensions.configure<org.jlleitschuh.gradle.ktlint.KtlintExtension> { version.set("1.8.0") }
        // After Kotlin's own rules (registered later on projects with the Kotlin plugin), so this one wins.
        afterEvaluate {
            configurations.matching { it.name.startsWith("ktlint") }.configureEach {
                resolutionStrategy.eachDependency {
                    if (requested.group == "org.jetbrains.kotlin") useVersion("2.2.21")
                }
            }
        }
    }

    repositories {
        mavenLocal()
        google()
        mavenCentral()
        maven { setUrl("https://jitpack.io") }
    }

    configurations.all {
        resolutionStrategy.eachDependency {
            when (requested.group) {
                "org.jetbrains.kotlin" -> {
                    if (requested.name.startsWith("kotlin-stdlib-jre")) {
                        with(requested) {
                            useTarget("$group:${name.replace("jre", "jdk")}:$version")
                        }
                    }
                    useVersion(deps.versions.kotlin)
                }
            }
        }
    }
}

subprojects {
    // NeoBandit: Kotlin bytecode target for every module (replaces the old per-module kotlinOptions).
    tasks.withType<org.jetbrains.kotlin.gradle.tasks.KotlinCompile>().configureEach {
        compilerOptions.jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17)
    }

    // NeoBandit: shared Android settings for every module (AGP 9 DSL).
    plugins.withType<com.android.build.gradle.api.AndroidBasePlugin> {
        apply(plugin = "org.jlleitschuh.gradle.ktlint")

        extensions.configure<com.android.build.api.dsl.CommonExtension>("android") {
            compileSdk {
                version =
                    release(deps.android.compileSdkVersion) { minorApiLevel = deps.android.compileSdkMinorVersion }
            }
            buildToolsVersion = deps.android.buildToolsVersion
            defaultConfig.minSdk = deps.android.minSdkVersion
            lint.abortOnError = true
            // https://issuetracker.google.com/issues/63150366
            lint.disable += setOf("UnusedResources", "InvalidPackage", "VectorPath", "TrustAllX509TrustManager")
            compileOptions.sourceCompatibility = JavaVersion.VERSION_17
            compileOptions.targetCompatibility = JavaVersion.VERSION_17
        }
        extensions.findByType<com.android.build.api.dsl.ApplicationExtension>()?.defaultConfig?.targetSdk =
            deps.android.targetSdkVersion
        extensions.findByType<com.android.build.api.dsl.TestExtension>()?.defaultConfig?.targetSdk =
            deps.android.targetSdkVersion
        // -PdebugOptimized makes the app's debug build non-debuggable; Play core modules must match.
        if (rootProject.hasProperty("debugOptimized")) {
            extensions.findByType<com.android.build.api.dsl.DynamicFeatureExtension>()?.buildTypes?.named("debug") {
                isDebuggable = false
            }
        }
    }

    configurations {
        all {
            exclude(group = "com.google.code.findbugs", module = "jsr305")
        }
    }
}

tasks {
    "clean"(Delete::class) {
        delete(layout.buildDirectory)
    }
}
