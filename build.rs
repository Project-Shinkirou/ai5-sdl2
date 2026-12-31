use std::{env, fs, path::PathBuf, process::Command};

fn run(cmd: &mut Command) {
    let status = cmd.status().expect("start native build tool");
    assert!(status.success(), "{cmd:?} returned {status}");
}

fn main() {
    let target = env::var("TARGET").unwrap();
    assert_eq!(
        env::var("HOST").unwrap(),
        target,
        "native checks run on the target host"
    );
    let root = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let build = out.join("build");
    println!("cargo:rerun-if-env-changed=SHINKI_COREKIT_ROOT");
    let include = env::var_os("SHINKI_COREKIT_ROOT")
        .map(PathBuf::from)
        .unwrap_or_else(|| root.parent().unwrap().join("corekit"))
        .join("Source/FamilyApi/shinki-emu-abi/include");
    for path in [
        ".shinki",
        "src/main.c",
        "README.md",
        "subprojects/libai5/LICENSE",
        "LICENSE",
    ] {
        println!("cargo:rerun-if-changed={path}");
    }
    println!("cargo:rerun-if-changed={}", include.display());
    run(Command::new("cmake")
        .args(["-S", ".shinki", "-B"])
        .arg(&build)
        .args(["-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"])
        .arg(format!("-DCOREKIT_INCLUDE={}", include.display())));
    run(Command::new("cmake").arg("--build").arg(&build));
    run(Command::new("ctest")
        .arg("--test-dir")
        .arg(&build)
        .arg("--output-on-failure"));
    let library = build.join("bin").join(format!(
        "{}shinki_emu_ai5_sdl2{}",
        env::consts::DLL_PREFIX,
        env::consts::DLL_SUFFIX
    ));
    assert!(library.is_file());
    println!("cargo:rerun-if-env-changed=SHINKI_AI5_WORKER");
    println!("cargo:rerun-if-env-changed=CORE_ATTRIBUTION");
    let mut resources = Vec::new();
    if target == "x86_64-pc-windows-msvc" {
        if let Some(worker) = env::var_os("SHINKI_AI5_WORKER") {
            let worker = PathBuf::from(worker)
                .canonicalize()
                .expect("worker staging directory");
            for item in ["ai5.exe", "fonts", "SDL2.dll", "SDL2_ttf.dll"] {
                assert!(worker.join(item).exists(), "missing worker asset {item}");
            }
            println!("cargo:rerun-if-changed={}", worker.display());
            resources.push(serde_json::json!({"source":worker,"dest":"Resources/worker"}));
        }
        assert!(
            env::var("CORE_ATTRIBUTION").unwrap_or_default().is_empty() || !resources.is_empty(),
            "standalone releases require the complete worker"
        );
    }
    if target == "x86_64-unknown-linux-gnu" {
        for path in [
            "src",
            "include",
            "meson.build",
            "meson_options.txt",
            "subprojects/libai5",
            "fonts",
        ] {
            println!("cargo:rerun-if-changed={path}");
        }
        println!("cargo:rerun-if-env-changed=SHINKI_AI5_LINUX_WORKER");
        let worker_executable = if let Some(path) = env::var_os("SHINKI_AI5_LINUX_WORKER") {
            let worker = PathBuf::from(path).canonicalize().expect("prebuilt Linux worker");
            println!("cargo:rerun-if-changed={}", worker.display());
            worker
        } else {
            let worker = out.join("worker");
            run(Command::new("pkg-config").args([
                "--exists",
                "libavcodec",
                "libavformat",
                "libavutil",
                "libswscale",
            ]));
            let mut setup = Command::new("meson");
            setup.arg("setup").arg(&worker).arg(&root).args([
                "-Dshinki=true",
                "--wrap-mode=nofallback",
                "--prefix=/usr",
                "--bindir=bin",
                "--buildtype=release",
            ]);
            if worker.join("build.ninja").is_file() {
                setup.arg("--reconfigure");
            }
            run(&mut setup);
            run(Command::new("meson")
                .args(["compile", "-C"])
                .arg(&worker)
                .args(["-j", "2", "ai5:executable"]));
            // Meson rewrites build-tree RUNPATH entries only during installation.
            let stage = out.join("installed");
            run(Command::new("meson")
                .args(["install", "--no-rebuild", "-C"])
                .arg(&worker)
                .arg("--destdir")
                .arg(&stage));
            stage.join("usr/bin/ai5")
        };
        println!("cargo:rerun-if-env-changed=SHINKI_AI5_LINUX_INPUTS");
        let inputs = out.join("native-inputs.json");
        if let Some(path) = env::var_os("SHINKI_AI5_LINUX_INPUTS") {
            let path = PathBuf::from(path).canonicalize().unwrap();
            println!("cargo:rerun-if-changed={}", path.display());
            let descriptor: serde_json::Value = serde_json::from_slice(&fs::read(path).unwrap()).unwrap();
            for entry in descriptor["runtime"].as_array().expect("Linux runtime candidates") {
                println!("cargo:rerun-if-changed={}", entry.as_str().unwrap());
            }
            fs::write(inputs, serde_json::to_vec(&descriptor).unwrap()).unwrap();
        } else {
            assert!(env::var("CORE_ATTRIBUTION").unwrap_or_default().is_empty(),
                    "Linux releases need the reviewed private runtime and notices");
            if inputs.exists() {
                fs::remove_file(inputs).unwrap();
            }
        }
        resources.push(serde_json::json!({"source":worker_executable,"dest":"Resources/ai5"}));
        resources.push(serde_json::json!({"source":root.join("fonts"),"dest":"Resources/fonts"}));
    }
    let report = serde_json::json!({
        "plugin_id": "ai5-sdl2",
        "target": target,
        "artifact_kind": "native-shared",
        "native_library": library,
        "resources": resources,
        "licenses": [
            {"source":root.join("LICENSE"),"dest":"licenses/ai5-sdl2-LICENSE"},
            {"source":root.join("subprojects/libai5/LICENSE"),"dest":"licenses/libai5-LICENSE"},
            {"source":root.join("subprojects/libai5/nulib/LICENSE"),"dest":"licenses/nulib-LICENSE"}
        ]
    });
    fs::write(out.join("core-build.json"), report.to_string()).unwrap();
}
