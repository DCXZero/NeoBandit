plugins {
    id("com.android.library")
    id("com.google.devtools.ksp")
}

dependencies {
    implementation(project(":retrograde-util"))
    implementation(project(":retrograde-app-shared"))

    implementation(deps.libs.androidx.room.runtime)
    implementation(deps.libs.androidx.room.ktx)
    implementation(deps.libs.kotlinxCoroutinesAndroid)

    ksp(deps.libs.androidx.room.compiler)
}

android {
    resourcePrefix = "libretrodb_"
    namespace = "com.swordfish.lemuroid.metadata.libretrodb"
}
