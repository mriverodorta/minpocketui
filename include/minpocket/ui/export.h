/* SPDX-License-Identifier: LGPL-2.1-only */
/* Copyright (C) 2026 Maikel Dorta */
#ifndef MINPOCKET_UI_EXPORT_H
#define MINPOCKET_UI_EXPORT_H

#if defined(_WIN32)
#define MP_UI_API
#elif defined(__GNUC__) || defined(__clang__)
#define MP_UI_API __attribute__((visibility("default")))
#else
#define MP_UI_API
#endif

#ifdef __cplusplus
#define MP_UI_BEGIN_DECLS extern "C" {
#define MP_UI_END_DECLS }
#else
#define MP_UI_BEGIN_DECLS
#define MP_UI_END_DECLS
#endif

#endif
