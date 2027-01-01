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
        versionCode = 45
        versionName = "0.30.1"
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

    // privado/, which is not here, may have drawings of our own. With -Plimpio they stay out.
    val own = rootProject.file("privado")
    if (own.isDirectory && !project.hasProperty("limpio")) {
        for (type in listOf("debug", "release")) {
            sourceSets.getByName(type).assets.srcDir(own.resolve("assets"))
            sourceSets.getByName(type).res.srcDir(own.resolve("res"))
        }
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
