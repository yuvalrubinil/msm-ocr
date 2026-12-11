import groovy.json.JsonSlurper
import org.jetbrains.kotlin.gradle.dsl.KotlinVersion

plugins {
    id("com.android.library")
    id("org.jetbrains.kotlin.plugin.compose")
    id("maven-publish")
}

val repo = file("../../../..")

android {
    namespace = "com.mathocr"
    compileSdk = 35 // apps need at least this
    ndkVersion = "30.0.16248370" // the prebuilt libraries need this one

    defaultConfig {
        minSdk = 24
        consumerProguardFiles("consumer-rules.pro")
        externalNativeBuild.cmake {
            arguments("-DANDROID_STL=c++_static", "-DCMAKE_BUILD_TYPE=Release")
            targets("mathocr_jni")
        }
        ndk.abiFilters += listOf("arm64-v8a", "x86_64")
    }
    externalNativeBuild.cmake {
        path = file("src/main/cpp/CMakeLists.txt")
        version = "3.31.6"
    }
    buildFeatures.compose = true
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    publishing.singleVariant("release") { withSourcesJar() }
}

// Any name that the app's own resources can't have by accident.
android.resourcePrefix = "mathocr_"

kotlin {
    // So that apps with an older Kotlin can use it.
    coreLibrariesVersion = "2.1.21"
    compilerOptions {
        languageVersion = KotlinVersion.KOTLIN_2_1
        apiVersion = KotlinVersion.KOTLIN_2_1
    }
}

// The CNN goes into the app as assets/mathocr/symbols.*
abstract class CopyModel : DefaultTask() {
    @get:InputDirectory abstract val from: DirectoryProperty
    @get:OutputDirectory abstract val into: DirectoryProperty
    @get:Inject abstract val files: FileSystemOperations

    @TaskAction
    fun copy() {
        files.sync {
            from(this@CopyModel.from) { include("symbols.param", "symbols.bin") }
            into(this@CopyModel.into.dir("mathocr"))
        }
    }
}
val copyModel = tasks.register<CopyModel>("copyModel") { from = repo.resolve("assets/model") }
androidComponents.onVariants { it.sources.assets?.addGeneratedSourceDirectory(copyModel, CopyModel::into) }

// Versions as low as possible: apps may use newer ones.
dependencies {
    api("androidx.activity:activity-compose:1.10.1")
    api("androidx.compose.ui:ui:1.8.3")
    implementation("androidx.compose.foundation:foundation:1.8.3")
    implementation("androidx.lifecycle:lifecycle-runtime-compose:2.8.7")
    implementation("androidx.core:core-ktx:1.16.0")
    val camerax = "1.5.3"
    implementation("androidx.camera:camera-camera2:$camerax")
    implementation("androidx.camera:camera-lifecycle:$camerax")
    implementation("androidx.camera:camera-view:$camerax")
}

publishing {
    publications.register<MavenPublication>("release") {
        groupId = "com.mathocr"
        artifactId = "scanner"
        version = (JsonSlurper().parse(repo.resolve("package.json")) as Map<*, *>)["version"] as String
        afterEvaluate { from(components["release"]) }
    }
    // The npm package carries the SDK with it: ./gradlew :scanner:publishReleasePublicationToNpmRepository
    repositories.maven {
        name = "npm"
        url = uri(repo.resolve("src/sdk/react-native/android/maven"))
    }
}
