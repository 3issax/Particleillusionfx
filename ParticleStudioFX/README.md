# Particle Studio FX — experimental OFX source project

Target: Windows x64, Sony Vegas Pro 10.0c Build 470. This is **source code and a cloud-build recipe**, not a precompiled or host-tested binary.

## What this first prototype implements

- OFX filter context intended to be dragged onto a video event.
- Particle presets: Fire, Frost, Sparks, Magic.
- Shape choices: Soft Circle, Streak, Diamond, Star-like square/diamond.
- Controls: count, size, speed, gravity, spread, lifetime, emitter X/Y, opacity.
- Particles are composited over the input image.

## Build without installing Visual Studio on your PC

The included GitHub Actions workflow builds on a hosted Windows runner. The runner has Microsoft's compiler installed; **you do not install Visual Studio locally**.

1. Create a new GitHub repository and upload the contents of this folder.
2. Open the repository's **Actions** tab.
3. Select **Build Particle Studio FX (Windows x64)** and choose **Run workflow** (or push to `main`).
4. When the run finishes, open it and download the `ParticleStudioFX-Windows-x64` artifact.
5. Extract the artifact. It contains `ParticleStudioFX.ofx.bundle`.
6. Copy `INSTALL.bat` into the extracted folder if it is not already there, then run it as administrator.
7. Restart Vegas and check Video FX for Particle Studio.

## Important compatibility notes

- Vegas Pro 10.0c is an old OFX host. OFX support and pixel-format negotiation can differ from current hosts. This prototype only advertises 8-bit RGBA. If Vegas requests another pixel format or rejects the plugin, it will need a compatibility adjustment.
- The source has not been compiled in this environment or tested inside Vegas 10. Do not treat the resulting artifact as verified until it loads and renders correctly in your installation.
- If the plugin does not appear, remove `ParticleStudioFX.ofx.bundle` from `%CommonProgramFiles%\OFX\Plugins` and send the host log/error message.

## License

The OpenFX API headers are fetched from the Academy Software Foundation's OpenFX repository. The plugin source in this project is provided as-is for experimentation.
