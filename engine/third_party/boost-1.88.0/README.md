# Boost 1.88.0 header subset

Unmodified `boost/multiprecision/`, `boost/config/`, `boost/config.hpp` and
`boost/version.hpp`, copied from the installed Unreal 5.8 third-party Boost
distribution. The portable core uses only the checked integer/rational backend
with `BOOST_MP_STANDALONE`. No Unreal header, linked Boost binary, installed
package or runtime network access is required.

The full Boost Software License accompanies these headers in `LICENSE_1_0.txt`.
`SOURCE.json` records the original header hashes. Copyright notices are retained.

Upstream: [Multiprecision 1.88.0](https://github.com/boostorg/multiprecision/tree/boost-1.88.0),
[Config 1.88.0](https://github.com/boostorg/config/tree/boost-1.88.0).
The [fixed-precision backend documentation](https://www.boost.org/doc/libs/1_88_0/libs/multiprecision/doc/html/boost_multiprecision/tut/ints/cpp_int.html)
describes checked overflow and bounded storage. This experiment uses a 512-bit
checked ceiling and treats exhaustion as failure; it does not silently wrap.
