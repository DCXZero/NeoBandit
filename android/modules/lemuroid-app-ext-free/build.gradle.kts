plugins {
    id("com.android.library")
}

// NeoBandit: the Google client for Drive sync's sign-in ("TVs and Limited Input devices"), given by
// the release build. Without it the app has no Drive sync.
fun googleClient(name: String): String {
    val value = System.getenv(name) ?: findProperty(name) as String? ?: ""
    return "\"${value.trim()}\""
}

android {
    namespace = "com.swordfish.lemuroid.ext"

    buildFeatures {
        buildConfig = true
    }

    defaultConfig {
        buildConfigField("String", "GOOGLE_CLIENT_ID", googleClient("NEOBANDIT_GOOGLE_CLIENT_ID"))
        buildConfigField("String", "GOOGLE_CLIENT_SECRET", googleClient("NEOBANDIT_GOOGLE_CLIENT_SECRET"))
    }
}

dependencies {
    implementation(project(":retrograde-util"))
    implementation(project(":retrograde-app-shared"))
    api(project(":lemuroid-drive-sync"))

    implementation(deps.libs.retrofit)
    implementation(deps.libs.okHttp3)
    implementation(deps.libs.androidx.ktx.core)
    implementation(deps.libs.androidx.lifecycle.commonJava8)
    implementation(deps.libs.androidx.activity.activity)
    implementation(deps.libs.kotlinxCoroutinesAndroid)

    testImplementation("junit:junit:4.13.2")
    testImplementation("org.json:json:20250517")
}
