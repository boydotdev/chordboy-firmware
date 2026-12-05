# ChordBoy 0.5 credits

**Will and ChordBoy contributors** wrote the independent chord instrument,
performance controls, banks, scheduler, save/backup adapters, patch UI, pixel
renderer, Todo Boy art/glyphs, tests and illustrated guide. GPL-3.0-only.

**Leo Kuroshita / [Hügelton Instruments](https://hugelton.com)**
([kurogedelic](https://github.com/kurogedelic)) created
[Felucca](https://github.com/hugelton/Felucca), our 1.6.1 platform: hardware,
audio, voices, effects, storage, USB/MIDI, loader and tools. Its PHASE waveforms
come from [CrispyZebra](https://github.com/hugelton/CrispyZebra); its DRUM voices,
Hügelton Sample Pack and FM6 factory patches remain in the shared engine data.
The MIT [Felucca-Engines](https://github.com/hugelton/Felucca-Engines) supplies
ANALOG, LOFI, TRIO, WHEEL, NOISE and shared DSP.

The following work remains in the image or its package:

- **Electrosmith and Emilie Gillet**: [DaisySP](https://github.com/electro-smith/DaisySP) physical models (MIT); **Emilie Gillet**: [Rings](https://github.com/pichenettes/eurorack) sympathetic strings (MIT).
- **Google Inc. and Pascal Gauthier**: msfa from [Dexed](https://github.com/asb2m10/dexed), FM6 synthesis (Apache-2.0).
- **Versilian Studios**: [VSCO-2 CE](https://github.com/sgossner/VSCO-2-CE) and [VCSL](https://github.com/sgossner/VCSL) instrument samples (CC0). Full source attribution is in `assets/samples-cc0/ATTRIBUTION.txt`.
- **The Inter Project Authors**: [Inter Tight](https://github.com/rsms/inter-tight), rasterized for platform safety screens (SIL OFL 1.1).
- **charlesvestal / [X0X](https://github.com/charlesvestal/fm1-x0x)**, **keremimo / [Melodee](https://github.com/keremimo/melodee)** and **zednaked / [Jangada](https://github.com/zednaked/jangada)**: second-core start/mailbox/guards, dual-core findings, FX split and hardening (GPL-3.0). ChordBoy links the support but leaves the second core stopped. X0X also informed Felucca’s browser emulator design.
- **JieLi Technology**: three AC79 SDK package inputs, SPL/configuration/EQ (Apache-2.0).
- **Tony Gies / [klattsch](https://github.com/tgies/klattsch)**: VOICE design reference (MIT; no code copied), with formant data from Klatt (1980) and Hillenbrand et al. (1995).

Felucca contributions retained through the platform include ChanceTheMaker’s
TRS MIDI/bend/sustain/clock work, jasonpersinger’s ROOM-reverb fix and
second-core work credited to gospodindilly-ops. Original per-file notices remain
unchanged; this list does not replace them. Source-only upstream assets keep
their own notices, as explained in [LICENSING.md](LICENSING.md).

On ChordBoy: **GLO tap → Options → About**, then K1–K4 to browse the compact
credits. Full licence texts ship in [LICENSE](LICENSE) and [LICENSES/](LICENSES/).
