plugins { id("com.android.application") }

android {
    namespace = "com.vruacom.rengine.lsg"
    compileSdk = 36
    ndkVersion = "30.0.16248370"

    defaultConfig {
        applicationId = "com.vruacom.rengine.lsg.asg"
        minSdk = 26
        targetSdk = 36
        versionCode = 11
        versionName = "1.1.0-asg"
        ndk { abiFilters += "arm64-v8a" }
        externalNativeBuild {
            cmake {
                arguments += listOf("-DRENGINE_LSG_BUILD_TESTS=OFF", "-DRENGINE_LSG_BUILD_VIEWER=OFF")
                cppFlags += listOf("-std=c++23", "-Wall", "-Wextra")
            }
        }
    }
    externalNativeBuild {
        cmake {
            path = file("../../../CMakeLists.txt")
            version = "3.22.1"
        }
    }
    packaging { jniLibs { useLegacyPackaging = false } }
}
