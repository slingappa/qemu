#
# Build libmbedtls as static library
#
mbedtls_sources = files('library/aes.c',
                        'library/aesni.c',
                        'library/aria.c',
                        'library/asn1parse.c',
                        'library/asn1write.c',
                        'library/bignum.c',
                        'library/bignum_core.c',
                        'library/camellia.c',
                        'library/ccm.c',
                        'library/chachapoly.c',
                        'library/chacha20.c',
                        'library/cipher.c',
                        'library/cipher_wrap.c',
                        'library/cmac.c',
                        'library/constant_time.c',
                        'library/ctr_drbg.c',
                        'library/des.c',
                        'library/ecdh.c',
                        'library/ecdsa.c',
                        'library/ecjpake.c',
                        'library/ecp.c',
                        'library/ecp_curves.c',
                        'library/entropy.c',
                        'library/entropy_poll.c',
                        'library/gcm.c',
                        'library/hmac_drbg.c',
                        'library/md.c',
                        'library/md5.c',
                        'library/nist_kw.c',
                        'library/oid.c',
                        'library/platform_util.c',
                        'library/poly1305.c',
                        'library/psa_crypto.c',
                        'library/psa_crypto_aead.c',
                        'library/psa_crypto_cipher.c',
                        'library/psa_crypto_client.c',
                        'library/psa_crypto_driver_wrappers_no_static.c',
                        'library/psa_crypto_ecp.c',
                        'library/psa_crypto_ffdh.c',
                        'library/psa_crypto_hash.c',
                        'library/psa_crypto_mac.c',
                        'library/psa_crypto_pake.c',
                        'library/psa_crypto_rsa.c',
                        'library/psa_crypto_slot_management.c',
                        'library/psa_crypto_storage.c',
                        'library/psa_its_file.c',
                        'library/psa_util.c',
                        'library/ripemd160.c',
                        'library/rsa.c',
                        'library/rsa_alt_helpers.c',
                        'library/sha1.c',
                        'library/sha256.c',
                        'library/sha3.c',
                        'library/sha512.c')

cc = meson.get_compiler('c')

mbedtls_cc_flags  = []
mbedtls_cc_flags += '-Wno-redundant-decls'

cc.get_supported_arguments(mbedtls_cc_flags)

mbedtls_inc_dirs = include_directories('include')

libmbedtls = static_library('mbedtls',
                            mbedtls_sources,
                            include_directories: mbedtls_inc_dirs,
                            c_args: mbedtls_cc_flags)

