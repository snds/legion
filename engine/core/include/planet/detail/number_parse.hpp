#pragma once

#include <charconv>

#if defined(__APPLE__)
#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <string>
#include <xlocale.h>
#endif

namespace planet::detail {
template<class T>
std::from_chars_result parse_number(const char* first,const char* last,T& value) {
  return std::from_chars(first,last,value);
}

#if defined(__APPLE__)
// Apple's libc++ floating from_chars requires macOS 26. Keep the core usable by
// the native host's macOS 14 target using its system C-locale decimal reader.
// Scan the same decimal prefix grammar first: no whitespace, leading '+', or hex.
// Locale and rounding are explicit; this never changes process-global locale.
inline std::from_chars_result parse_number(const char* first,const char* last,double& value) {
  const char* p=first;
  if(p==last)return {first,std::errc::invalid_argument};
  const bool negative=*p=='-';if(negative)++p;
  auto matches=[&](const char* literal,std::size_t length){
    if(static_cast<std::size_t>(last-p)<length)return false;
    for(std::size_t i=0;i<length;++i){char c=p[i];if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');if(c!=literal[i])return false;}return true;
  };
  // Preserve from_chars nonfinite prefixes so existing validators retain their
  // precise finite-value diagnostics. No public source/view accepts the values.
  if(matches("inf",3)){
    p+=matches("infinity",8)?8:3;value=negative?-std::numeric_limits<double>::infinity():std::numeric_limits<double>::infinity();return {p,{}};
  }
  if(matches("nan",3)){
    p+=3;
    if(p!=last&&*p=='('){const char* q=p+1;while(q!=last&&((*q>='a'&&*q<='z')||(*q>='A'&&*q<='Z')||(*q>='0'&&*q<='9')||*q=='_'))++q;if(q!=last&&*q==')')p=q+1;}
    value=std::copysign(std::numeric_limits<double>::quiet_NaN(),negative?-1.:1.);return {p,{}};
  }
  bool digits=false;
  while(p!=last&&*p>='0'&&*p<='9'){digits=true;++p;}
  if(p!=last&&*p=='.'){
    ++p;while(p!=last&&*p>='0'&&*p<='9'){digits=true;++p;}
  }
  if(!digits)return {first,std::errc::invalid_argument};
  if(p!=last&&(*p=='e'||*p=='E')){
    const char* exponent=p++;
    if(p!=last&&(*p=='+'||*p=='-'))++p;
    const char* begin=p;while(p!=last&&*p>='0'&&*p<='9')++p;
    if(p==begin)p=exponent;
  }
  static locale_t const c_locale=newlocale(LC_NUMERIC_MASK,"C",nullptr);
  if(!c_locale)return {first,std::errc::invalid_argument};
  const std::string token(first,p);
  const int previous_rounding=std::fegetround();
  if(previous_rounding!=FE_TONEAREST)std::fesetround(FE_TONEAREST);
  const int previous_errno=errno;
  errno=0;char* end=nullptr;const double parsed=strtod_l(token.c_str(),&end,c_locale);
  const int range_error=errno;
  errno=previous_errno;
  if(previous_rounding!=FE_TONEAREST)std::fesetround(previous_rounding);
  if(end!=token.c_str()+token.size())return {first,std::errc::invalid_argument};
  // strtod may flag representable subnormals as ERANGE; from_chars accepts them.
  if(!std::isfinite(parsed)||(range_error==ERANGE&&parsed==0))return {p,std::errc::result_out_of_range};
  value=parsed;return {p,{}};
}
#endif
} // namespace planet::detail
