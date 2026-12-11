plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

android {
    namespace = "com.mathocr.example"
    compileSdk = 36
    defaultConfig {
        applicationId = "com.mathocr.example"
        minSdk = 24
        targetSdk = 36
        versionCode = 1
        versionName = "1.0"
    }
    buildTypes {
        release {
            isMinifyEnabled = true // also checks that the SDK survives it
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"))
            signingConfig = signingConfigs.getByName("debug")
        }
    }
    buildFeatures.compose = true
}

dependencies {
    implementation(project(":scanner")) // an app of your own: "com.mathocr:scanner:0.1.0"
    implementation("androidx.compose.foundation:foundation:1.8.3")
}
