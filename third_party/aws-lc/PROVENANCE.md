AWS-LC 5.19.0, commit 99ba05918ab9a80159d7404f8aefc2c21fb668ed

Source: https://codeload.github.com/aws/aws-lc/tar.gz/99ba05918ab9a80159d7404f8aefc2c21fb668ed

SHA256: 7580d3eae309b7215d3b73ac91f305c18bb87d82d854ed5b0846ad8e757b3e6e

Archive size: 160528863 bytes. The build does not fetch it.
`cmake/BprAwsLcSha256Provider.cmake` fetches the nine files it uses at that
commit, from `https://raw.githubusercontent.com/aws/aws-lc/<commit>/`, and pins
each by its own SHA-256. All nine were compared with the archive above on
2026-12-25 and are the same bytes:

| File | Use |
|---|---|
| `generated-src/ios-aarch64/crypto/fipsmodule/sha256-armv8.S` | macOS, Apple silicon |
| `generated-src/mac-x86_64/crypto/fipsmodule/sha256-x86_64.S` | macOS, Intel |
| `generated-src/linux-aarch64/crypto/fipsmodule/sha256-armv8.S` | Linux, ARM |
| `generated-src/linux-x86_64/crypto/fipsmodule/sha256-x86_64.S` | Linux, x86-64 |
| `include/openssl/{asm_base,arm_arch,target,boringssl_prefix_symbols_asm}.h` | the assembly's own includes |
| `LICENSE` | retained beside this record, verbatim |

The assembly is generated upstream from the CRYPTOGAMS Perl by Andy Polyakov
for the OpenSSL project. It is unmodified. The compiler's command line renames
its block functions with a `bpr_awslc_` prefix; upstream already hides them.
No other AWS-LC code, build or test runs. It is widely deployed and well
tested; it is not formally verified, unlike HACL*, which stays the fallback and
the reference it is tested against.

It is one of the owner-approved core libraries (RFC-BPR-0080 r6, 2026-12-25)
and computes the core's SHA-256 on macOS and Linux through
`src/core/src/sha256_awslc.cpp` only. Windows does not use it: its files there
are NASM.

The assembly and `arm_arch.h` are Apache-2.0; `asm_base.h` and `target.h` are
ISC; `boringssl_prefix_symbols_asm.h` is Apache-2.0 OR ISC, as each file says.

License SHA256: 8a363c35c80246c8d0274a99ac50d33fc7ffbdf93ad3743e65fab30a277f77c6.
