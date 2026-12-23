# Converters

All converters are used in the same way:

```
PROGRAM INPUT [NEVENTS] [options]
  INPUT            generator output (plain or .gz)
  NEVENTS          number of events to convert (default: all)
  -n N             the same as NEVENTS
  -o OUTPUT        output file (default: INPUT name with .mcDst.root)
  --config FILE    SMASH config.yaml or JAM jam.inp (for the run header)
  --table FILE     particle code table (UrQMD only)
  --keep-elastic   also store events without interactions
  -h, --help       this help
```

`NEVENTS` counts events of the generator, not time steps.

If an error occurs (for example a truncated input file), the program prints
the file name and line number and removes the incomplete output file.

## Events without interaction

By default, events in which nothing happened are not stored. They are still
counted in `run()->nEvents()`, so you can normalise to the cross section.

| Generator | An event is skipped if |
|---|---|
| UrQMD | the counter of inelastic collisions is 0 at the last output time |
| SMASH | `scattering_projectile_target` is `no` (old versions: `empty` is `yes`) |
| JAM | the number of collisions of the event is 0 |

## What is stored

| Field | UrQMD | SMASH | JAM |
|---|---|---|---|
| particle `status()` | 0 | `proc_type_origin` (limited to one byte) | JAM status (at most 127) |
| particle `mate()` | tag of the last interaction (UrQMD): the number of the collision or decay minus 1. NOT a particle index | none | none |
| particle `parent()`, children, decay | none | none | none |
| event `npart()` | UrQMD 4.0 only (Glauber value) | -1 | Glauber value from JAM |
| event `ncoll()` | -1 | -1 | Glauber value from JAM |
| event `comment()` | line with the collision counters | empty | `npart=... ncoll=... ncollBB=...` |
| event `phi()` | 0 | 0 | 0 |

"none" means `McParticle::kNoIndex` (65535), or -1 for `decay()`.

## UrQMD 3.4 and UrQMD 4.0

UrQMD 4.0 changed the numbers of the baryons (for example Lambda: 27 became
41). Therefore there are two programs, and each one refuses files of the other
version:

```sh
urqmd2mc    test.f13 1000      # UrQMD 3.x, table input/urqmd_pdg.dat
urqmd40_2mc test.f13 1000      # UrQMD 4.x, table input/urqmd40_pdg.dat
```

### Which output: f13 or f14?

Both are written by default. In the UrQMD input file, a line `f13` or `f14`
switches that file **off**. The environment variables `ftn13` and `ftn14` set
the file names.

| File | Use it for | Positions and momenta |
|---|---|---|
| ftn13 | analysis of the final state | values at **freeze-out** |
| ftn14 | time evolution | snapshot at each output time |

The output times are set with `tim` in the input file, for example
`tim 40 20`. Each output time becomes one tree entry.

### Limitations

- Output with reconstructed resonances (`CTOption(68)=1`) is not supported.
- Only ftn13 and ftn14 are read.
- UrQMD 4.0 has new heavy resonances without an official PDG code. N(1875) gets
  the codes of SMASH (9902114, 9902214). The heavier ones, for example
  N(2570) and Delta(2420), are stored with PDG = 0. They can appear only in
  intermediate time steps (ftn14) or if decays are switched off.
- A particle with an unknown code is stored with PDG = 0, and a summary is
  printed at the end.
- Codes of particles produced by PYTHIA (`|ityp|` above 1000) are decoded as
  `|ityp| - 1000`, with the same sign.

## SMASH

Switch on the particle list in the OSCAR2013 format, **Extended** version, in
`config.yaml`:

```yaml
Output:
    Particles:
        Format: ["Oscar2013"]
        Extended: True
```

Convert:

```sh
smash2mc particle_lists.oscar --config config.yaml
```

- `--config` fills the nuclei, momenta and impact parameter range of the run
  header from the section `Modi: Collider:`. Without it these are 0 and you get
  a warning. The reader of the configuration is simple: keep the layout that
  SMASH writes.
- With the Extended output, a particle that collided is moved back along its
  velocity to the time of its **last collision** (kinetic freeze-out).
  Particles without collisions keep the written position.
- Without the Extended output the positions are those at the output time.
- The initial state (`in` blocks) is not stored.
- Each ensemble is counted as a separate event. Event numbers count from 0.
- `full_event_history` and binary formats are not supported.
- The old program `converters/oscar2013ext.cpp` is deprecated and not built.


## JAM2

The default output of JAM is used (`phase.dat` or `phase.dat.gz`):

```sh
jam2mc phase.dat.gz --config jam.inp
```

- `--config` reads the beams, energy and impact parameter range from your
  `jam.inp`. Entries that are missing get the JAM default values. Without
  `--config` these fields are 0.
- JAM writes each particle at the point of its last collision.
- Dead particles (negative status) are not stored.
- There is one tree entry per event.
- **JAM uses the newer 6-digit PDG codes for excited baryons**, for example
  N(1440)0 = 202112. UrQMD tables use other codes (N(1440)0 = 12112). Take this
  into account when you compare generators. ROOT may not know the new codes.


## PYTHIA 8

`pythia8gen` generates events with PYTHIA 8 and writes McDst directly. Build it
with `cmake -DMCDST_WITH_PYTHIA8=ON` (`pythia8-config` must be in `PATH`) or
with `make pythia2mc`. See `pythia8gen --help`.

## Other

- `hijing2mc.cpp` needs the software of the STAR experiment and is not built.
- TGlauberMC output is not converted.
