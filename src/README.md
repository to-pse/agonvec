# Module sources

Keep implementation files and private headers here. Place the public
interface in `include/agonvec/`. For each new module, add its name to
`AGONVEC_AVAILABLE` and list its C and assembly sources as root-relative paths in
`AGONVEC_<name>_SOURCES` in `mk/agonvec.mk`. Keep target-specific code
separate from logic exercised by host tests.
