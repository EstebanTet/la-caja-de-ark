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
        versionCode = 43
        versionName = "0.29.0"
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

    // -Plimpio: without the drawings made again, which go apart (tools/pack.py), and with an icon of our own.
    if (project.hasProperty("limpio")) {
        val out = rootProject.file("tools/pack.txt").readLines().filter { it.isNotBlank() }
        androidResources.ignoreAssetsPattern = out.joinToString(":") { if (it.endsWith("/")) "!<dir>" + it.dropLast(1) else "!" + it.substringAfterLast("/") }
        for (type in listOf("debug", "release")) sourceSets.getByName(type).res.srcDir("src/limpio/res")
    }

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
