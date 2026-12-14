#ifndef MXVM_EXPORTS_HPP
#define MXVM_EXPORTS_HPP

#if defined(_MSC_VER) && defined(mxvm_EXPORTS)
#define MXVM_DATA_API __declspec(dllexport)
#elif defined(_MSC_VER)
#define MXVM_DATA_API __declspec(dllimport)
#else
#define MXVM_DATA_API
#endif

#endif
