# PHOT Smoke Test Checklist

Run on Windows x64 after building with:
```powershell
cmake -B build -A x64
cmake --build build --config Release
```

## Verification Checklist
- [ ] cmake configure + build succeeds in Release x64
- [ ] demo_host.exe launches, shows rotating triangle
- [ ] pressing ~ toggles the PHOT Overlay window
- [ ] sample.plugin appears in logs as loaded
- [ ] State tab shows mock subjects updating each frame
- [ ] moving motion.multiplier slider visibly changes mock subject motion
- [ ] closing demo_host runs on_unload for sample.plugin
- [ ] phot.log contains expected lines, no errors
