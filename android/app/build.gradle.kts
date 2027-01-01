plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

val d11 = Regex("VERSION='(.+?)'").find(rootProject.file("../tools/pack.py").readText())!!.groupValues[1]      // the same as the other systems
val keystore = providers.gradleProperty("dd11.keystore").orNull

android {
    namespace = "synth.d11"
    compileSdk = 36
    ndkVersion = "29.0.14206865"

    defaultConfig {
        applicationId = "synth.dd11.android"      // from before it was called D11: another one would be another app, without the own sounds
        minSdk = 33
        targetSdk = 36
        versionCode = d11.split(".").fold(0) { n, part -> n * 100 + part.toInt() }
        versionName = d11
        ndk.abiFilters += "arm64-v8a"
        externalNativeBuild.cmake.arguments += "-DANDROID_STL=c++_shared"
    }

    signingConfigs {
        if (keystore != null) create("release") {
            storeFile = file(keystore)
            storePassword = providers.gradleProperty("dd11.password").get()
            keyAlias = "dd11"
            keyPassword = storePassword
        }
    }

    buildTypes {
        release { signingConfig = signingConfigs.findByName("release") ?: signingConfigs.getByName("debug") }
        debug { applicationIdSuffix = providers.gradleProperty("suffix").getOrElse(".debug") }      // a second copy is a piano that can be pulled out, by uninstalling it
    }

    externalNativeBuild.cmake {
        path = file("src/main/cpp/CMakeLists.txt")
        version = "3.31.6"
    }
    buildFeatures {
        prefab = true
        buildConfig = true
    }
    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}

kotlin { compilerOptions.jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17 }

dependencies { implementation("com.google.oboe:oboe:1.11.2") }
