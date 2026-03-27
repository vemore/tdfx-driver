/* SPDX-License-Identifier: MIT */
/*
 * tdfx_drm.h -- Public header for the tdfx driver
 *
 * The tdfx DRM driver does not define any custom ioctls.
 * This header exists as a placeholder for the UAPI interface.
 * The upstream kernel never shipped a tdfx_drm.h because the
 * driver relies entirely on the generic DRM legacy interface.
 */

#ifndef __TDFX_DRM_H__
#define __TDFX_DRM_H__

#include "drm.h"

#if defined(__cplusplus)
extern "C" {
#endif

/* No custom ioctls defined for tdfx */

#if defined(__cplusplus)
}
#endif

#endif /* __TDFX_DRM_H__ */
