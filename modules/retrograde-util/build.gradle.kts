plugins {
    id("com.android.library")
    id("org.jetbrains.kotlin.plugin.compose")
}

android {
    namespace = "com.swordfish.lemuroid.common"

    buildFeatures {
        compose = true
    }
}

dependencies {
    api(deps.libs.timber)

    implementation(platform(deps.libs.androidx.compose.composeBom))
    implementation(deps.libs.androidx.compose.runtime)
    implementation(deps.libs.androidx.compose.unit)
    implementation(deps.libs.androidx.compose.ui)

    implementation(deps.libs.androidx.documentfile)
    implementation(deps.libs.androidx.lifecycle.runtime)
    implementation(deps.libs.kotlinxCoroutinesAndroid)

    implementation(deps.libs.androidx.paging.common)
    implementation(deps.libs.androidx.paging.runtime)
}
