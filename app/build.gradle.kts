plugins {
    id("com.android.application")
}

android {
    namespace = "com.lacajadeark"
    compileSdk = 36
    ndkVersion = "30.0.16248370"

    defaultConfig {
        applicationId = "com.lacajadeark"
        minSdk = 30
        targetSdk = 36
        versionCode = 34
        versionName = "0.23.0"
        ndk { abiFilters += "arm64-v8a" }  // the AYN Thor
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.31.5"
        }
    }

    // The letters of the screen that asks for the game; the rest are the game's own.
    sourceSets.getByName("main").assets.srcDir("../fonts")

    testOptions.unitTests.isIncludeAndroidResources = true
    testOptions.unitTests.all { test ->
        System.getenv("ARK_FAKE")?.let { test.jvmArgs("-Djava.library.path=$it") }
        test.outputs.upToDateWhen { false }
    }

    buildTypes {
        release {
            // Signed afterwards with the real key: tools/apk.sh
            signingConfig = null
        }
    }
}

dependencies {
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.robolectric:robolectric:4.16.1")
}
