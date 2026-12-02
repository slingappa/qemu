# Ventana Micro Systems Authentication Library (VMSAUTH)

VMSAUTH Library is meant to serve the  purpose of performing cryptographic operations like calculation of SHA-384/ 512 values and ECDSA Digital Signature verification. It also facilitates the end-to-end authentication of proprietary content embedded/ attached alongside zStage signed bundle.

It is not meant to be a general purpose exhaustive cryptographic library.

## Development

VMSAUTH supports GNU Make and comes with a simple Makefile that generates `libvmsauth.a` under `build` and test binaries under `build\test` directory.

### libvmsauth.a
```
// clean the existing build
make clean

// Default library without debug logs, compiler optimizations are on
make / make lib

// Enable debug logs, build library and tests, compiler optimizations are off
make VMSAUTH_DEBUG=y VMSAUTH_TESTS=y all

// Cross compilation
make CROSS_COMPILE=<compiler prefix>
```
The platform vendors may also integrate vmsauth sources directly into the platform microcontroller firmware and extend firmware build system to build the vmsauth sources rather than using `libvmsauth.a`.

## Documentation
VMSAUTH supports doxygen which can generate both html and pdf documentation under `build\docs` directory.
```
make docs
```

This generates pdf file `build/docs/latex/refman.pdf` and html documentation at `build/docs/html`.

## Test
Build test binaries/ applications -
```
make clean VMSAUTH_DEBUG=n VMSAUTH_TESTS=y all
make clean VMSAUTH_DEBUG=y VMSAUTH_TESTS=y all
```
Refer: [README in test folder](test/README.md)

## License

VMSAUTH is provided under [2-Clause BSD License](COPYING.BSD)
