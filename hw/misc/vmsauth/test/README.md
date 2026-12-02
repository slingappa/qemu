
# 1. Overview

This directory add tests for VMSAUTH library (presently supported and tested for native x86 target ONLY)

# 2. Running tests

build and run tests

# build the tests
```
$ make clean VMSAUTH_DEBUG=n VMSAUTH_TESTS=y all
$ make clean VMSAUTH_DEBUG=y VMSAUTH_TESTS=y all
```

# execute the tests
```
$ ./build/test/test_base.elf
```
Initialising VMS Auth ... Succeeded.
VMSAUTH Library Version returned by vmsauth_get_version() ==>> (v1.2)
All is well that ends well.

Note: M, N >= 0.
      In actual execution, M.N will vary as per the version being tested.

```
$ ./build/test/test_sha.elf LICENSE
```
Initialising VMS Auth ... Succeeded.
VMSAUTH Library Version returned by vmsauth_get_version() ==>> (v1.2)
Computing sha384 and sha512 of file: LICENSE with filesize: 666
    => sha384: eae6342015203872271cb68f0e284c930f8c6dd34322179ec390cd17eab32037e99bb89ffdbd6d7901c332c3a063b3fb
    => sha512: 797c68b90a03c7f5d607f1bf81b46530f90f1963f3bdff0b8d19aeccd5c15d56834e2bf242d50fa4ea89f6ea265b1a2ba5616430da54cdbf61b5255af5169221

All is well that ends well.

```
$ ./build/test/test_sigv.elf \
	a636f7a58d11affd722d32bd75756961b21c2c887c10653f44eb3137350e6fac298242641ad164740311f56c2d0ff9c4 \
	3c55ab54e1db1ad5e39f62056e6fd93f852f66dc1dab5870d4976279fe36b9d5edec0efe4cb7ab8220524d89e7be5e6d \
	6236c791baa185fa60fb403dfa00d8e181613d3d3d096b1966dfebec5f440ca72c79fbde5cacb9bf2623476b6706754e \
	357758c9241ab1f17a5699348501b219750c838dc098a6599ccc3af747bdd030cca0c008bf62e5b9c7766e6789ab551f \
	23171a54ddfa5e913379203f53959af1a9a92833236d5f7edee362ca0bdfb232ff082f0788999de243d42dc7b2764c5f
```
usage: ./test_sigv.elf sha384 pubk.x pubk.y sign.r sign.s (all data must be in big-endian format).
Initialising VMS Auth ... Succeeded.
VMSAUTH Library Version returned by vmsauth_get_version() ==>> (v1.2)
ECDSA384 Signature Verification ... Succeeded.
All is well that ends well.

```
$ ./build/test/test_zsbundle.elf zstage.bin.signed
```
usage: ./test_zsbundle.elf path_to/zstage.bin.signed
Initialising VMS Auth ... Succeeded.
VMSAUTH Library Version returned by vmsauth_get_version() ==>> (v1.2)
 Zstage Bin Size = 1149296	 Zstage Footer Size = 3792	 Zstage Bundle Size = 1153088
 Number of Keys  = 4 		 Verification KeyId = 2
Zstage Image Bundle Authentication ... Succeeded.
All is well that ends well.

This one is a bit more involved comprehensive test and depends on signed zstage binary generated as per the proprietary format. Generation of signed zstage binary is outside the scope of VMSAUTH module, but it is capable of performing the end-to-end authentication of proprietary content embedded/ attached alongside zStage signed bundle and verification of the embedded digital signature.
