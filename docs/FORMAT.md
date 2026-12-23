# The McDst file format

A file `name.mcDst.root` contains:

| Object | Class | Content |
|---|---|---|
| tree `McDst` | `TTree` | one entry per event, or per time step of an event |
| branch `Event` | `TClonesArray` of `McEvent` | exactly one `McEvent` per entry |
| branch `Particle` | `TClonesArray` of `McParticle` | the particles of the entry |
| object `run` | `McRun` | one description of the whole run |

The tree is written with split level 99: each member is a separate branch, for
example `Particle.fPx`.

Units: GeV, GeV/c, GeV/c^2, fm, fm/c, rad, mb. Natural units with c = 1.

## Frames

McDst does not boost anything. Momenta and coordinates are in the computational
frame of the generator (for example the center-of-mass frame or the laboratory
frame, as you configured the generator). The beam moves along z. The momenta
`pProj` and `pTarg` of the run header are given per nucleon in the same frame.

## Entries, events and time steps

A generator may write one event several times, at different times. Each time is
a separate tree entry. `stepNumber()` counts them from 0, `numberOfSteps()`
gives how many there are, `stepTime()` gives the time.

For UrQMD, `numberOfSteps()` is computed from the settings (total time divided
by the output step). An ftn13 file normally has one entry per event even if
this number is larger than 1.

So `chain()->GetEntries()` is **not** always the number of events. The number
of events also differs from `run()->nEvents()` when events without interaction
were skipped (see below).

## McEvent

| Member | Type | Getter | Unit | Meaning and special values |
|---|---|---|---|---|
| `fEventNr` | `UInt_t` | `eventNr()` | | event number |
| `fB` | `Float_t` | `b()`, `impact()` | fm | impact parameter |
| `fPhi` | `Float_t` | `phi()` | rad | reaction plane angle. The converters for UrQMD, SMASH and JAM store 0 |
| `fNes` | `UShort_t` | `numberOfSteps()` | | number of time steps (maximum 65535) |
| `fStepNr` | `UShort_t` | `stepNumber()` | | time step, counted from 0 |
| `fStepT` | `Float_t` | `stepT()`, `stepTime()` | fm/c | time of this step |
| `fComment` | `TString` | `comment(str)` | | depends on the generator |
| `fNpart` | `Short_t` | `npart()` | | number of participants, -1: not known |
| `fNcoll` | `Short_t` | `ncoll()` | | number of binary collisions, -1: not known. Values above 32767 are stored as 32767 by the setter |

## McParticle

| Member | Type | Getter | Unit | Meaning and special values |
|---|---|---|---|---|
| `fIndex` | `UShort_t` | `index()` | | position of the particle in its entry: 0, 1, 2 ... |
| `fPdg` | `Int_t` | `pdg()` | | PDG code, 0: unknown particle |
| `fStatus` | `Char_t` | `status()` | | depends on the generator |
| `fParent` | `UShort_t` | `parent()` | | index of the parent, 65535: none or unknown |
| `fParentDecay` | `UShort_t` | `parentDecay()` | | parent decay index, 65535: unknown |
| `fMate` | `UShort_t` | `mate()` | | tag of the last interaction (UrQMD): the number of the collision or decay minus 1. NOT a particle index. 65535: none, unknown, or larger than 65534 |
| `fDecay` | `Short_t` | `decay()` | | decay index, -1: not decayed or unknown |
| `fChild[2]` | `UShort_t` | `firstChild()`, `lastChild()` | | children, 65535: none or unknown |
| `fPx, fPy, fPz` | `Float_t` | `px()`, `py()`, `pz()` | GeV/c | momentum |
| `fX, fY, fZ` | `Float_t` | `x()`, `y()`, `z()` | fm | position |
| `fT` | `Float_t` | `t()` | fm/c | time of this position |
| `fE` | `Float_t` | `energy()`, `e()` | GeV | energy from the generator |

Useful computed values (not stored):

| Method | Meaning |
|---|---|
| `pt()`, `ptot()`, `eta()`, `phi()` | from the momentum. For pT = 0, `eta()` is about +-1e11 |
| `mass()` | invariant mass from E and momentum |
| `pdgMass()` | mass from the ROOT table, **-999** if ROOT does not know the code |
| `isKnownToRoot()` | true if ROOT knows the PDG code |
| `charge()` | charge in units of **&#124;e&#124;/3** (ROOT convention): pi+ gives 3 |
| `electricCharge()` | charge in units of **e**, computed from the PDG code, works for every code |
| `tau()` | proper time, -0.5 outside the light cone |
| `etaS()` | space-time rapidity; infinite or NaN outside the light cone |

## Index convention

Indices are stored in unsigned 16-bit numbers. "No particle" is written as -1
and read back as **65535** (`McParticle::kNoIndex`). Use `hasParent()`
and `hasChildren()` instead of comparing with -1.

Consequences:

- an entry with more than 65535 particles cannot index all of them;
- files from very old converters may contain 0 or arbitrary numbers where an
  index is not defined.

## McRun

The object is named `run`.

| Member | Type | Getter | Meaning |
|---|---|---|---|
| `fGenerator` | `TString` | `generator(str)` | generator name and version |
| `fComment` | `TString` | `comment(str)` | options of the generator |
| `fDecayer` | `TString` | `decayer(str)` | decayer description |
| `fAProj`, `fZProj` | `Short_t` | `aProj()`, `zProj()` | mass number and charge of the projectile (A = -1: pion, A = 0: photon) |
| `fPProj` | `Float_t` | `pProj()` | projectile momentum per nucleon (GeV/c) |
| `fATarg`, `fZTarg` | `Short_t` | `aTarg()`, `zTarg()` | the same for the target |
| `fPTarg` | `Float_t` | `pTarg()` | target momentum per nucleon (GeV/c) |
| `fBMin`, `fBMax` | `Float_t` | `bMin()`, `bMax()` | impact parameter range (fm) |
| `fBWeight` | `Bool_t` | `bWeight()` | 0: geometrical weights (b db), 1: flat distribution |
| `fPhiMin`, `fPhiMax` | `Float_t` | `phiMin()`, `phiMax()` | reaction plane angle range (rad) |
| `fXSection` | `Float_t` | `xSection()` | cross section (mb), 0 if not given |
| `fNEvents` | `UInt_t` | `nEvents()` | number of events processed, including skipped ones |

`sqrtS()`, `nnSqrtS()`, `betaCM()` and `gammaCM()` are computed from these.

When files are merged with `hadd`, `McRun::Merge()` adds `fNEvents`, keeps the
other values of the first file and warns if the runs differ.

## Backward compatibility

Old files must stay readable. The rules:

1. Never remove, reorder or change the type of a stored member.
2. Never rename the tree (`McDst`), the branches (`Event`, `Particle`), the
   object `run` or the classes.
3. `McEvent` and `McParticle` are written without the `TObject` part
   (`IgnoreTObjectStreamer()`). Every program that writes these classes must
   make the same call (`McDstReader` and the converters do it). **Never** make
   this call for `McRun`: see the comment in `src/McRun.cxx`.
4. `McRun` has a hand-written `Streamer()`. It reads files with and without the
   `TObject` part.

### How to add a member safely

1. Add the member **after** the existing ones.
2. Give it a sensible value in the default constructor (old files do not have
   it, so readers will see this value).
3. Increase the version number in `ClassDef(ClassName, N)`.
4. For `McRun` only: write the member at the end of `Streamer()` and read it
   only if the stored version is new enough.
5. Test with a file made before your change: read it and merge it with a new
   file using `hadd`.
6. Update this document and [CHANGELOG.md](../CHANGELOG.md).

An older library may not be able to use files with the new member. Tell the
users to update McDst.
