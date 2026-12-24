plugins {
    id("com.android.application")
}

android {
    namespace = "com.x68kre.clean"
    compileSdk = 36
    ndkVersion = "28.2.13676358"

    defaultConfig {
        applicationId = "com.x68kre.clean"
        minSdk = 28
        targetSdk = 36
        versionCode = 1
        versionName = "1.0.0"

        ndk {
            abiFilters += listOf("arm64-v8a")
        }

        externalNativeBuild {
            cmake {
                cppFlags += listOf("-std=c++20", "-O3", "-DNDEBUG", "-fexceptions", "-fno-strict-aliasing")
                cFlags += listOf("-O3", "-DNDEBUG", "-fno-strict-aliasing")
            }
        }
    }

    // X68K_RE release signing configuration (read from environment variables only)
    val x68kReKeystorePath = System.getenv("X68K_RE_KEYSTORE_PATH")
    val x68kReKeystorePassword = System.getenv("X68K_RE_KEYSTORE_PASSWORD")
    val x68kReKeyAlias = System.getenv("X68K_RE_KEY_ALIAS")
    val x68kReKeyPassword = System.getenv("X68K_RE_KEY_PASSWORD")
    val hasX68kReReleaseSigning =
        !x68kReKeystorePath.isNullOrBlank() &&
            !x68kReKeystorePassword.isNullOrBlank() &&
            !x68kReKeyAlias.isNullOrBlank() &&
            !x68kReKeyPassword.isNullOrBlank()

    signingConfigs {
        create("release") {
            if (hasX68kReReleaseSigning) {
                storeFile = file(x68kReKeystorePath!!)
                storePassword = x68kReKeystorePassword
                keyAlias = x68kReKeyAlias
                keyPassword = x68kReKeyPassword
            }
        }
    }

    buildTypes {
        release {
            signingConfig = if (hasX68kReReleaseSigning) {
                signingConfigs.getByName("release")
            } else {
                // Fallback to debug keystore for local installable test release builds
                signingConfigs.getByName("debug")
            }
            isMinifyEnabled = false
            proguardFiles(
                getDefaultProguardFile("proguard-android-optimize.txt"),
                "proguard-rules.pro"
            )
        }
        debug {
            isJniDebuggable = true
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    packaging {
        jniLibs {
            useLegacyPackaging = true
        }
    }
}

dependencies {
    implementation("androidx.core:core-ktx:1.13.1")
    implementation("androidx.appcompat:appcompat:1.7.0")
    implementation("androidx.documentfile:documentfile:1.0.0")
}
