
# 1. Overview

This dir add tests for VMS AUTH library

# 2. Running tests

build and run tests

```
# build the tests
$ make all / make tests

# execute the tests
$ ./build/test/test_base.elf
Initialising VMS Auth ...
 VMSAUTH:         vmsauth_init(): 024 HW Mode Init Not Yet Supported.
 VMSAUTH:         vmsauth_init(): 020 SW Mode Init Success.
 VMSAUTH:         vmsauth_init(): 036 ===========================================================
 VMSAUTH:         vmsauth_init(): 040 Ventana VMSAUTH Library Version (vM.N)
 VMSAUTH:         vmsauth_init(): 042 ===========================================================
VMSAUTH Library Version obtained by calling vmsauth_get_version() ==> (vM.N)
All is well that ends well.

```
M, N >= 0. In actual execution, M.N will vary as per the version being tested.

