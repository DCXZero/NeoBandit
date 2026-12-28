// NeoBandit: Google Drive save sync, used by every version of the app. Only open source libraries:
// each version brings its own sign-in (DriveAccess).
plugins {
    id("com.android.library")
}

android {
    namespace = "com.swordfish.lemuroid.drive"
}

dependencies {
    implementation(project(":retrograde-util"))
    api(project(":retrograde-app-shared"))

    implementation(deps.libs.gdrive.apiClient)
    implementation(deps.libs.gdrive.apiServicesDrive)
    implementation(deps.libs.kotlinxCoroutinesAndroid)
}
