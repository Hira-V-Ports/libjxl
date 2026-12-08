/* hirav: what CMake's generate_export_header writes for a static build (Hira-V links libjxl into its own
 * libraries, whose exports are chosen by visibility: hirav/README.hira-v.md). */
#ifndef JXL_THREADS_EXPORT_H
#define JXL_THREADS_EXPORT_H
#define JXL_THREADS_EXPORT
#define JXL_THREADS_NO_EXPORT
#define JXL_THREADS_DEPRECATED
#define JXL_THREADS_DEPRECATED_EXPORT
#define JXL_THREADS_DEPRECATED_NO_EXPORT
#endif
