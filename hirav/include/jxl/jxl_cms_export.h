/* hirav: what CMake's generate_export_header writes for a static build (Hira-V links libjxl into its own
 * libraries, whose exports are chosen by visibility: hirav/README.hira-v.md). */
#ifndef JXL_CMS_EXPORT_H
#define JXL_CMS_EXPORT_H
#define JXL_CMS_EXPORT
#define JXL_CMS_NO_EXPORT
#define JXL_CMS_DEPRECATED
#define JXL_CMS_DEPRECATED_EXPORT
#define JXL_CMS_DEPRECATED_NO_EXPORT
#endif
