/**
 * This file contains the definitions and declarations for the ai-coustics
 * SDK, including initialization, processing, and configuration functions. The
 * ai-coustics SDK provides advanced machine learning models that can be used
 * in audio streaming contexts.
 *
 * Copyright (C) ai-coustics GmbH - All Rights Reserved
 *
 * Unauthorized copying, distribution, or modification of this file,
 * via any medium, is strictly prohibited.
 *
 * For inquiries, please contact: systems@ai-coustics.com
 */


#ifndef AIC_EXPERIMENTAL_H
#define AIC_EXPERIMENTAL_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include "aic.h"

/**
 * Configurable parameters for handover detection.
 */
enum AicHandoverDetectorParameter
#if defined(__cplusplus) || __STDC_VERSION__ >= 202311L
  : uint32_t
#endif // defined(__cplusplus) || __STDC_VERSION__ >= 202311L
 {
  /**
   * Controls the probability threshold for handover detection.
   *
   * A handover detector model predicts a probability of a handover event for each audio frame.
   *
   * The handover detector compares the model's prediction to this threshold to determine
   * whether a handover event has happened. The threshold has to be crossed for a minimum duration
   * given by the model in order for the detector to report a handover event.
   *
   * **Range:** 0.0 to 1.0.
   *
   * **Default:** model-specific
   */
  AIC_HANDOVER_DETECTOR_PARAMETER_THRESHOLD = 0,
};
#ifndef __cplusplus
#if __STDC_VERSION__ >= 202311L
typedef enum AicHandoverDetectorParameter AicHandoverDetectorParameter;
#else
typedef uint32_t AicHandoverDetectorParameter;
#endif // __STDC_VERSION__ >= 202311L
#endif // __cplusplus

typedef struct AicBatchEnhancer AicBatchEnhancer;

typedef struct AicBatchEnhancerStream AicBatchEnhancerStream;

typedef struct AicBatchEnhancerStreamContext AicBatchEnhancerStreamContext;

typedef struct AicHandoverDetector AicHandoverDetector;

typedef struct AicHandoverDetectorContext AicHandoverDetectorContext;

#ifdef __cplusplus
extern "C" {
#endif // __cplusplus

/**
 * Creates a new batched audio enhancer instance from an enhancement or bypass model.
 *
 * Inference runs single-threaded on the CPU. Multiple batch enhancers can be created to batch process
 * audio in different threads/cores, or to switch between different enhancement models at runtime.
 *
 * The enhancer aggregates the audio submitted by its associated streams, constructs a batch with them,
 * and runs it through the model. This is more efficient than running an `AicEnhancer` for each stream separately.
 *
 * The compute scales with the size of the batch . With an empty batch, the enhancer does not run the model at all.
 * Processing larger batches is generally more efficient than processing several smaller ones.
 *
 * Audio configuration can be set separately for each stream.
 * Each stream submits one audio block at a time. The maximum length of that audio block is
 * determined by `max_audio_duration_ms_per_stream`. It is best to keep the block size similar across streams,
 * as the enhancer breaks the batch into smaller batches sharing the same block size, which is less efficient
 * than processing a single batch with uniform block size.
 *
 * The enhancer pre-allocates emough memory for `max_streams` streams to run blocks of
 * `max_audio_duration_ms_per_stream` each.
 *
 * The requested maximum duration is rounded up to whole model hops.
 * Use `aic_batch_enhancer_get_max_audio_duration_ms_per_stream` to query the effective limit,
 * which may be greater than the value supplied at creation.
 *
 * The same `AicModel` instance may be passed to this function more than once:
 * each call creates an independent enhancer that shares the underlying model
 * data internally.
 *
 * # Parameters
 * - `enhancer`: Receives the enhancer instance. Must not be NULL.
 * - `model`: Model instance to process. Must not be NULL.
 * - `max_streams`: Maximum number of streams that can be batched with this enhancer. Must be positive.
 * - `max_audio_duration_ms_per_stream`: Maximum length of a stream's audio block in milliseconds. Must be positive and finite.
 * - `license_key`: Null-terminated license key. Must not be NULL.
 * - `otel_config`: Currently ignored: the batch enhancer does not report OpenTelemetry data yet.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Enhancer created successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `enhancer`, `model` or `license_key` is NULL
 * - `AIC_ERROR_CODE_PARAMETER_OUT_OF_RANGE`: `max_streams` or `max_audio_duration_ms_per_stream` is invalid
 * - `AIC_ERROR_CODE_LICENSE_FORMAT_INVALID`: License key format is incorrect
 * - `AIC_ERROR_CODE_LICENSE_VERSION_UNSUPPORTED`: License version is not compatible with the SDK version
 * - `AIC_ERROR_CODE_LICENSE_EXPIRED`: License key has expired
 * - `AIC_ERROR_CODE_MODEL_TYPE_UNSUPPORTED`: The model is not an enhancement or bypass model
 * - `AIC_ERROR_CODE_INTERNAL_ERROR`: An internal SDK error occurred. This is a bug.
 *   Consider reporting the error to the ai-coustics team.
 *
 * # Safety
 * - The `enhancer` pointer must be valid, writable, and not aliased.
 * - The `model`'s backing buffer/file must outlive the enhancer and its streams.
 * - This function allocates memory. Avoid calling it from real-time audio threads.
 */
AicErrorCode aic_batch_enhancer_create_cpu(struct AicBatchEnhancer **enhancer,
                                           const AicModel *model,
                                           size_t max_streams,
                                           float max_audio_duration_ms_per_stream,
                                           const char *license_key,
                                           const AicOtelConfig *otel_config);

/**
 * Creates a new batched audio enhancer instance from an enhancement or bypass model.
 *
 * Inference runs using CUDA kernels on an NVIDIA GPU.
 * Multiple batch enhancers can be created to switch between different enhancement models at runtime.
 *
 * The enhancer aggregates the audio submitted by its associated streams, constructs a batch with them,
 * and runs it through the model. This is more efficient than running an `AicEnhancer` for each stream separately.
 *
 * The compute scales with the size of the batch . With an empty batch, the enhancer does not run the model at all.
 * Processing larger batches is generally more efficient than processing several smaller ones.
 *
 * Audio configuration can be set separately for each stream.
 * Each stream submits one audio block at a time. The maximum length of that audio block is
 * determined by `max_audio_duration_ms_per_stream`. It is best to keep the block size similar across streams,
 * as the enhancer builds a single batch by padding shorter blocks with silence to match the longest block, which
 * wastes compute and memory bandwidth.
 *
 * The enhancer pre-allocates emough memory for `max_streams` streams to run blocks of
 * `max_audio_duration_ms_per_stream` each.
 *
 * The requested maximum duration is rounded up to whole model hops.
 * Use `aic_batch_enhancer_get_max_audio_duration_ms_per_stream` to query the effective limit,
 * which may be greater than the value supplied at creation.
 *
 * The CUDA driver, cuBLAS and cuDNN are loaded at runtime. CUDA 13.0 or newer
 * (driver R580+) is required. Device memory is allocated and initialized in this call.
 *
 * The enhancer uses the GPU device associated with CUDA ordinal 0.
 * Device selection can be controlled by setting the `CUDA_VISIBLE_DEVICES` and
 * `CUDA_DEVICE_ORDER` environment variables before the process is launched.
 * Refer to the [CUDA documentation](https://docs.nvidia.com/cuda/cuda-programming-guide/05-appendices/environment-variables.html)
 * for further details.
 *
 * This function returns `AIC_ERROR_CODE_DEVICE_UNAVAILABLE` if the SDK fails to find
 * a usable GPU. This may happen if there is no usable CUDA driver, or if cuBLAS or
 * cuDNN is missing or too old.  The libraries are loaded by name, so they must be
 * on the library search path or already loaded into the process. Check that
 * `CUDA_VISIBLE_DEVICES` is not empty.
 *
 * The same `AicModel` instance may be passed to this function more than once:
 * each call creates an independent enhancer that shares the underlying model
 * data internally.
 *
 * # Parameters
 * - `enhancer`: Receives the enhancer instance. Must not be NULL.
 * - `model`: Model instance to process. Must not be NULL.
 * - `max_streams`: Maximum number of streams that can be batched with this enhancer. Must be positive.
 * - `max_audio_duration_ms_per_stream`: Maximum length of a stream's audio block in milliseconds. Must be positive and finite.
 * - `license_key`: Null-terminated license key. Must not be NULL.
 * - `otel_config`: Currently ignored: the batch enhancer does not report OpenTelemetry data yet.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Enhancer created successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `enhancer`, `model` or `license_key` is NULL
 * - `AIC_ERROR_CODE_PARAMETER_OUT_OF_RANGE`: `max_streams` or `max_audio_duration_ms_per_stream` is invalid
 * - `AIC_ERROR_CODE_LICENSE_FORMAT_INVALID`: License key format is incorrect
 * - `AIC_ERROR_CODE_LICENSE_VERSION_UNSUPPORTED`: License version is not compatible with the SDK version
 * - `AIC_ERROR_CODE_LICENSE_EXPIRED`: License key has expired
 * - `AIC_ERROR_CODE_MODEL_TYPE_UNSUPPORTED`: The model is not an enhancement or bypass model
 * - `AIC_ERROR_CODE_BACKEND_UNSUPPORTED`: This build of the SDK has no CUDA support
 * - `AIC_ERROR_CODE_DEVICE_UNAVAILABLE`: No GPU could be found
 * - `AIC_ERROR_CODE_DEVICE_OUT_OF_MEMORY`: Insufficient GPU memory. Reduce the number of streams and/or the maximum audio duration.
 * - `AIC_ERROR_CODE_INTERNAL_ERROR`: An internal SDK error occurred. This is a bug.
 *   Consider reporting the error to the ai-coustics team.
 *
 * # Safety
 * - The `enhancer` pointer must be valid, writable, and not aliased.
 * - The `model`'s backing buffer/file must outlive the enhancer and its streams.
 * - This function allocates memory. Avoid calling it from real-time audio threads.
 */
AicErrorCode aic_batch_enhancer_create_cuda(struct AicBatchEnhancer **enhancer,
                                            const AicModel *model,
                                            size_t max_streams,
                                            float max_audio_duration_ms_per_stream,
                                            const char *license_key,
                                            const AicOtelConfig *otel_config);

/**
 * Releases all resources associated with an enhancer instance.
 *
 * After calling this function, the enhancer becomes invalid.
 * This function is safe to call with NULL.
 *
 * # Lifetime and ownership
 * The `enhancer` holds a shared reference to the model data, so it can be destroyed
 * independently of the model, in any order. Destroying it releases that reference.
 *
 * Streams associated with the enhancer must be destroyed separately.
 *
 * Once the enhancer has been destroyed, any streams associated with it are no longer allowed to
 * process audio. Further audio submissions are rejected. Blocks still queued are completed with
 * `AIC_ERROR_CODE_PROCESSING_NOT_ALLOWED` and can be received as delayed dry audio.
 * Any registered all-submitted callback is also called.
 *
 * # Parameters
 * - `enhancer`: Enhancer instance to destroy. Can be NULL.
 *
 * # Safety
 * - The `enhancer` pointer must have been created by `aic_batch_enhancer_create_cpu`
 *   or `aic_batch_enhancer_create_cuda` when non-NULL.
 * - This function is not real-time safe. It deallocates memory and may wait for telemetry shutdown.
 * - No other call may use the enhancer concurrently or afterwards.
 */
void aic_batch_enhancer_destroy(struct AicBatchEnhancer *enhancer);

/**
 * Runs the model on the audio all streams have submitted so far, and makes
 * the results available to them. If no streams have submitted audio this function
 * returns immediately.
 *
 * An application can run this function at a cadence of its choice.
 * The enhancer may be run with incomplete batches (e.g. 4 streams out of 8 have submitted audio).
 * This is a trade-off between latency and throughput. The application may choose to run the enhancer
 * more frequently with smaller batches to reduce latency, or less frequently with larger batches to
 * increase throughput.
 *
 * A callback can be registered with `aic_batch_enhancer_register_all_submitted_callback` to notify
 * the application when all active streams have work queued.
 * Do not call `aic_batch_enhancer_run` directly from the callback.
 *
 * This function is not meant to be called from audio threads. We recommend calling it from a
 * dedicated processing thread. When using the CUDA backend, this function performs system calls and
 * it may allocate.
 *
 * # Parameters
 * - `enhancer`: Enhancer instance. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: All selected work was processed
 * - `AIC_ERROR_CODE_NULL_POINTER`: `enhancer` is NULL
 * - `AIC_ERROR_CODE_DEVICE_OUT_OF_MEMORY`: The GPU ran out of memory in this call
 * - `AIC_ERROR_CODE_INTERNAL_ERROR`: An internal SDK error occurred. This is a bug.
 *   Consider reporting the error to the ai-coustics team. The model failed in this
 *   call or an earlier call.
 *
 * # Safety
 * - The `enhancer` pointer must have been created by
 *   `aic_batch_enhancer_create_cpu` or `aic_batch_enhancer_create_cuda`.
 * - This function is not real-time safe on CUDA. It performs system calls and
 *   it may allocate.
 * - Calls to this function must not overlap. Other thread-safe enhancer operations
 *   may run concurrently. The enhancer must not be destroyed while this call is active.
 */
AicErrorCode aic_batch_enhancer_run(struct AicBatchEnhancer *enhancer);

/**
 * Reports the maximum duration of audio that can be submitted by a stream associated with
 * the given enhancer, in milliseconds.
 *
 * This value may be greater than the `max_audio_duration_ms_per_stream` supplied to
 * `aic_batch_enhancer_create_cpu` or `aic_batch_enhancer_create_cuda`, because the
 * requested maximum duration is rounded up to whole model hops at creation.
 *
 * # Parameters
 * - `enhancer`: Enhancer instance. Must not be NULL.
 * - `duration_ms`: Receives the duration. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Duration retrieved successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `enhancer` or `duration_ms` is NULL
 *
 * # Safety
 * - The `enhancer` pointer must have been created by
 *   `aic_batch_enhancer_create_cpu` or `aic_batch_enhancer_create_cuda`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - The `duration_ms` output pointer must be valid, writable, and not aliased.
 * - Do not destroy the enhancer while this call is active.
 */
AicErrorCode aic_batch_enhancer_get_max_audio_duration_ms_per_stream(const struct AicBatchEnhancer *enhancer,
                                                                     float *duration_ms);

/**
 * Replaces the bearer token on a running enhancer.
 *
 * Use this when your license key is a JWT and needs to be refreshed
 * before it expires. Calling this with a renewed token lets you stay authenticated
 * without tearing down and recreating the enhancer: audio processing continues
 * uninterrupted, the enhancer stays valid, and the new token is used for all
 * subsequent authentication against the ai-coustics backend.
 *
 * In-place updates are only supported when both the originally configured key and
 * the new token are JWTs. Other license types cannot be swapped in this way.
 *
 * On any error the call is a no-op: the previously active token remains in use and
 * the telemetry session is unaffected (no backoff, no interruption to processing).
 *
 * On success the swap is applied immediately and is **not** gated on backend
 * acceptance. The token is validated locally for format only; if the backend later
 * rejects it (e.g. expired or revoked), the SDK retries it under backoff rather than
 * rolling back to the prior token, and audio processing is eventually disabled if no
 * accepted token arrives in time. Supplying a known-good token via this call during
 * that window recovers the session.
 *
 * Safe to call concurrently with `aic_batch_enhancer_run`.
 *
 * # Parameters
 * - `enhancer`: Enhancer instance. Must not be NULL.
 * - `token`: Null-terminated string containing the new JWT. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Token replaced successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `enhancer` or `token` is NULL
 * - `AIC_ERROR_CODE_LICENSE_FORMAT_INVALID`: New token could not be parsed; the existing token stays in use
 * - `AIC_ERROR_CODE_TOKEN_UPDATE_UNSUPPORTED`: The original or new key does not support in-place updates; the existing token stays in use
 *
 * # Safety
 * - The `enhancer` pointer must have been created by
 *   `aic_batch_enhancer_create_cpu` or `aic_batch_enhancer_create_cuda`.
 * - This function is not real-time safe.
 * - Thread-safe: Can be called from any thread.
 * - Do not destroy the enhancer while this call is active.
 * - `token` must point to a valid null-terminated string.
 */
AicErrorCode aic_batch_enhancer_update_bearer_token(const struct AicBatchEnhancer *enhancer,
                                                    const char *token);

/**
 * Terminates the telemetry session associated with this enhancer.
 *
 * Once the request has been handled, the enhancer is no longer allowed to
 * process audio. Audio submissions by associated streams are rejected.
 *
 * Queued blocks are completed with `AIC_ERROR_CODE_PROCESSING_NOT_ALLOWED` and
 * can be received as delayed dry audio.
 *
 * An in-flight model run discards its results if it observes termination before
 * making them available. Otherwise, its results can still become available without
 * being replaced by delayed dry audio and `AIC_ERROR_CODE_PROCESSING_NOT_ALLOWED`.
 * Results already available before termination remain available.
 * This function does not wait for an in-flight model run.
 *
 * Completion callbacks for queued blocks resolved by this call are called here.
 * A submission overlapping termination may invoke its callback on the submitting thread.
 * For blocks already being processed, callbacks are called on the thread running
 * `aic_batch_enhancer_run` when that work finishes. Any registered all-submitted
 * callback is also called.
 *
 * This function is meant to be used in lifecycle management events.
 * A telemetry session is automatically stopped when an enhancer is destroyed.
 *
 * However, in cases where this SDK is integrated with languages with automatic
 * memory management, object deallocation could be delayed - for example, until the
 * garbage collector runs. Use this function to start termination on demand.
 *
 * This function blocks until the telemetry session is terminated, unless another
 * session is still alive. In that case, this function returns early and termination
 * happens asynchronously. The wait depends on all active SDK telemetry sessions,
 * including sessions belonging to other processor types.
 *
 * Processing cannot be restarted. Create a new enhancer to process audio again.
 *
 * # Parameters
 * - `enhancer`: Enhancer instance. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Termination requested successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `enhancer` is NULL
 *
 * # Safety
 * - The `enhancer` pointer must have been created by
 *   `aic_batch_enhancer_create_cpu` or `aic_batch_enhancer_create_cuda`.
 * - This function is not real-time safe. It may block until the session is terminated.
 * - Thread-safe: Can be called from any thread.
 * - Do not destroy the enhancer while this call is active.
 */
AicErrorCode aic_batch_enhancer_terminate_session(struct AicBatchEnhancer *enhancer);

/**
 * Registers `callback` so that it's called when the enhancer has audio queued
 * for every active stream (initialized streams). This is a hint that the application can call
 * `aic_batch_enhancer_run` to process the queued audio.
 *
 * If this returns `AIC_ERROR_CODE_SUCCESS`, `callback` is called
 * exactly once. Otherwise, it is not called. It is called:
 * - In this call, if all active streams already have work queued
 * - In the `aic_batch_enhancer_stream_submit` call that completes the set, on its thread
 * - When queued work becomes complete due to a stream leaving the active set due to
 *   either `aic_batch_enhancer_stream_destroy` or `aic_batch_enhancer_stream_initialize` being called,
 *   on that call's thread
 * - When the next registration replaces it, on that call's thread
 * - On termination or enhancer destruction
 * - When the model fails (this is a bug, consider reporting it to the ai-coustics team)
 *
 * The last three do not mean that every active stream has work queued.
 *
 * An initialized stream that stops submitting, such as a paused one, stops
 * the callback from being called until it submits again. Streams that pause
 * for long should be destroyed.
 *
 * Once the callback is called, it is consumed. The application must register a new callback
 * to be notified of the next set of streams with queued audio.
 *
 * The callback may run before this call returns. Set up any data needed by the callback before registration.
 * Since the callback could be called from an audio thread, the callback should be short and it should not block.
 *
 * # Parameters
 * - `enhancer`: Enhancer instance. Must not be NULL.
 * - `callback`: Must not be NULL.
 * - `user_data`: Passed to `callback`. May be NULL. Any data accessed by the callback
 *   must remain valid until the callback has finished executing.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: `callback` is registered, or was already called
 * - `AIC_ERROR_CODE_NULL_POINTER`: `enhancer` or `callback` is NULL
 * - `AIC_ERROR_CODE_PROCESSING_NOT_ALLOWED`: The enhancer was terminated
 * - `AIC_ERROR_CODE_INTERNAL_ERROR`: An internal SDK error occurred. This is a bug.
 *   Consider reporting the error to the ai-coustics team.
 *
 * # Safety
 * - The `enhancer` pointer must have been created by
 *   `aic_batch_enhancer_create_cpu` or `aic_batch_enhancer_create_cuda`.
 * - `callback` must return normally. Exceptions or panics must not escape the callback.
 * - `callback` must be safe to call from any thread.
 * - `callback` must not call any SDK functions.
 * - Any data accessed through `user_data` must remain valid until the callback finishes.
 *   Access from other threads must be synchronized as needed.
 * - This function is not real-time safe. It allocates memory.
 * - Thread-safe: Can be called from any thread.
 * - Do not destroy the enhancer while this call is active.
 */
AicErrorCode aic_batch_enhancer_register_all_submitted_callback(struct AicBatchEnhancer *enhancer,
                                                                void (*callback)(void *user_data),
                                                                void *user_data);

/**
 * Creates a stream for a batch enhancer, which can be used to submit and receive blocks of audio.
 * It counts toward the enhancer's `max_streams` until it is destroyed.
 *
 * # Parameters
 * - `stream`: Receives the stream instance. Must not be NULL.
 * - `enhancer`: Enhancer instance. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Stream created successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `stream` or `enhancer` is NULL
 * - `AIC_ERROR_CODE_TOO_MANY_STREAMS`: The enhancer already has `max_streams` streams
 *
 * # Safety
 * - This function allocates memory. Avoid calling it from real-time audio threads.
 * - The `stream` output pointer must be valid, writable, and not aliased.
 * - The `enhancer` pointer must point to a valid `AicBatchEnhancer`.
 * - Thread-safe with respect to the enhancer.
 * - Do not destroy the enhancer while this call is active.
 */
AicErrorCode aic_batch_enhancer_stream_create(struct AicBatchEnhancerStream **stream,
                                              const struct AicBatchEnhancer *enhancer);

/**
 * Releases all resources associated with a stream instance.
 *
 * After calling this function, the stream becomes invalid and it stops
 * counting toward the enhancer's `max_streams`.
 *
 * If a block was submitted but not yet received, it is discarded and its completion callback is called here,
 * or on the thread running `aic_batch_enhancer_run` if it is already processing the block.
 *
 * This function is safe to call with NULL.
 *
 * # Parameters
 * - `stream`: Stream instance to destroy. Can be NULL.
 *
 * # Safety
 * - The `stream` pointer must have been created by `aic_batch_enhancer_stream_create` when non-NULL.
 * - This function is not real-time safe.
 * - This function is not thread-safe. Ensure no other threads are using the
 *   stream while it is being destroyed.
 */
void aic_batch_enhancer_stream_destroy(struct AicBatchEnhancerStream *stream);

/**
 * Configures the stream for a specific audio format.
 *
 * This function must be called before processing any audio.
 * For the lowest delay use the sample rate and block size returned by
 * `aic_model_get_optimal_sample_rate` and `aic_model_get_optimal_block_size`.
 *
 * If a block was submitted but not yet received, it is discarded and its completion callback is called
 * either here or on the thread running `aic_batch_enhancer_run` if it is already processing the block.
 *
 * If initialization fails, the stream is left uninitialized. A successful
 * initialization must be completed before submitting another block.
 *
 * Successful reinitialization clears buffered audio and processing history.
 * The configured stream parameters are retained.
 *
 * # Parameters
 * - `stream`: Stream instance to configure. Must not be NULL.
 * - `sample_rate`: Audio sample rate in Hz (8000 - 192000).
 * - `block_size`: Number of samples per submitted block (the maximum, if `variable_block_size` is `true`).
 * - `variable_block_size`: If `true`, permits shorter calls at the cost of added delay;
 *   calls larger than `block_size` are always rejected.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Configuration accepted
 * - `AIC_ERROR_CODE_NULL_POINTER`: `stream` is NULL
 * - `AIC_ERROR_CODE_AUDIO_CONFIG_UNSUPPORTED`: Configuration is not supported, including
 *   blocks longer than the enhancer's maximum audio duration per stream
 *
 * # Safety
 * - The `stream` pointer must have been created by `aic_batch_enhancer_stream_create`.
 * - This function allocates memory. Avoid calling it from real-time audio threads.
 * - This function is not thread-safe. Do not use the stream from any other
 *   thread while this call is active. Its context APIs may be called concurrently.
 */
AicErrorCode aic_batch_enhancer_stream_initialize(struct AicBatchEnhancerStream *stream,
                                                  uint32_t sample_rate,
                                                  size_t block_size,
                                                  bool variable_block_size);

/**
 * Submits one audio block for later batch processing.
 *
 * Once submitted, the block is queued for processing by `aic_batch_enhancer_run`.
 * The audio block is copied, so the caller can reuse the buffer pointed to by `audio_ptr`
 * after this function returns. This function returns after queuing the block, without
 * waiting for processing to complete.
 *
 * Once processing is complete, the processed block can be received with
 * `aic_batch_enhancer_stream_receive`. No blocks can be submitted until the previous block
 * has been received or discarded. Discarded blocks cannot be received.
 *
 * The `callback` is called exactly once for every accepted or discarded block:
 * - Once `aic_batch_enhancer_run` processed it
 * - On termination of the batch enhancer
 * - On model failure (this is a bug, consider reporting it to the ai-coustics team)
 * - When the block is discarded by `aic_batch_enhancer_stream_initialize`
 * - When the block is discarded by `aic_batch_enhancer_stream_destroy`
 *
 * It is usually called on the thread running `aic_batch_enhancer_run`, but can be called on any thread,
 * including inside this call, e.g. when the block is smaller than the model's required input size, the
 * block is ready immediately.
 *
 * The callback may run before this call returns. Set up any data needed by the callback before submission.
 * Since the callback could be called from the audio thread, the callback should be short and it should not block.
 * Any data accessed by an accepted block's callback must remain valid until the callback finishes.
 *
 * If this function returns an error, the block is not submitted and the callback is not retained or called.
 *
 * # Parameters
 * - `stream`: Initialized stream instance. Must not be NULL.
 * - `audio_ptr`: Pointer to a mono audio block of `audio_len` samples. Must not be NULL.
 * - `audio_len`: Number of samples in the block (must match `block_size` from initialization, or if `variable_block_size` was enabled, must be ≤ `block_size`).
 * - `callback`: Called exactly once for each accepted block, including on failure or discard.
 *   Not called if submission returns an error. Must not be NULL.
 * - `user_data`: Passed to `callback`. May be NULL. Any data accessed by the callback
 *   must remain valid until the callback has finished executing.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Block submitted
 * - `AIC_ERROR_CODE_NULL_POINTER`: `stream`, `audio_ptr` or `callback` is NULL
 * - `AIC_ERROR_CODE_NOT_INITIALIZED`: Stream has not been initialized
 * - `AIC_ERROR_CODE_INVALID_OPERATION`: The previous block has not been received yet
 * - `AIC_ERROR_CODE_AUDIO_CONFIG_MISMATCH`: Block size mismatch
 * - `AIC_ERROR_CODE_PROCESSING_NOT_ALLOWED`: The enhancer was terminated
 * - `AIC_ERROR_CODE_INTERNAL_ERROR`: An internal SDK error occurred. This is a bug.
 *   Consider reporting the error to the ai-coustics team. The model failed.
 *
 * # Safety
 * - The `stream` pointer must have been created by `aic_batch_enhancer_stream_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - This function is not thread-safe. Do not use the stream from any other
 *   thread while this call is active. Its context APIs may be called concurrently.
 * - `callback` must return normally. Exceptions or panics must not escape the callback.
 * - `callback` must be safe to call from any thread.
 * - `callback` must not call any SDK functions.
 * - Any data accessed through `user_data` must remain valid until the callback finishes.
 *   Access from other threads must be synchronized as needed.
 * - `audio_ptr` must point to `audio_len` valid, initialized samples and remain
 *   readable and unmodified for the duration of this call.
 */
AicErrorCode aic_batch_enhancer_stream_submit(struct AicBatchEnhancerStream *stream,
                                              const float *audio_ptr,
                                              size_t audio_len,
                                              void (*callback)(void *user_data),
                                              void *user_data);

/**
 * Writes the processed previously-submitted block to the buffer pointed to by `audio_ptr`.
 *
 * An unprocessed block may be received in the following scenarios:
 * - Processing was not allowed
 * - The model failed (this is a bug, consider reporting it to the ai-coustics team)
 * - The enhancer was terminated before processing the block
 *
 * In these cases, the block is received as the delayed dry signal and
 * the corresponding error is returned. Do not retry receiving that block after any of these results.
 *
 * Once a block is received, the next one can be submitted.
 *
 * Other errors leave the buffer at `audio_ptr` unchanged and preserve any submitted block.
 * The most common error is `AIC_ERROR_CODE_NOT_READY`, which indicates that the block is still
 * being processed and the caller should try again later.
 *
 * # Parameters
 * - `stream`: Stream instance. Must not be NULL.
 * - `audio_ptr`: Receives `audio_len` processed samples. Must not be NULL.
 * - `audio_len`: Number of samples in the block. Must equal the length of the submitted block.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: The block was received
 * - `AIC_ERROR_CODE_NULL_POINTER`: `stream` or `audio_ptr` is NULL
 * - `AIC_ERROR_CODE_NOT_READY`: A block is submitted but its result is not ready
 * - `AIC_ERROR_CODE_INVALID_OPERATION`: No submitted block is awaiting receipt
 * - `AIC_ERROR_CODE_AUDIO_CONFIG_MISMATCH`: `audio_len` differs from the submitted block
 * - `AIC_ERROR_CODE_PROCESSING_NOT_ALLOWED`: Received, but processing was not allowed
 *   or the enhancer was terminated
 * - `AIC_ERROR_CODE_INTERNAL_ERROR`: An internal SDK error occurred. This is a bug.
 *   Consider reporting the error to the ai-coustics team. The block was received,
 *   but the model failed.
 *
 * # Safety
 * - The `stream` pointer must have been created by `aic_batch_enhancer_stream_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - This function is not thread-safe. Do not use the stream from any other
 *   thread while this call is active. Its context APIs may be called concurrently.
 * - `audio_ptr` must point to `audio_len` valid, initialized samples and remain
 *   writable for the duration of this call. No other access to these samples is
 *   allowed while this call is active.
 */
AicErrorCode aic_batch_enhancer_stream_receive(struct AicBatchEnhancerStream *stream,
                                               float *audio_ptr,
                                               size_t audio_len);

/**
 * Creates a batch stream context for thread-safe control APIs.
 *
 * Use the returned context to reset the stream, access parameters,
 * and use other thread-safe functions that operate on `AicBatchEnhancerStreamContext`.
 *
 * # Parameters
 * - `context`: Receives the stream context. Must not be NULL.
 * - `stream`: Stream instance. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Context created successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `stream` or `context` is NULL
 *
 * # Safety
 * - The `stream` pointer must have been created by `aic_batch_enhancer_stream_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Do not call this while a function that is not thread-safe, such as
 *   `aic_batch_enhancer_stream_submit`, uses the stream.
 * - Existing contexts may be used concurrently.
 * - The `context` output pointer must be valid, writable, and not aliased.
 */
AicErrorCode aic_batch_enhancer_stream_context_create(struct AicBatchEnhancerStreamContext **context,
                                                      const struct AicBatchEnhancerStream *stream);

/**
 * Releases a stream context.
 *
 * After calling this function, the context becomes invalid.
 * This function is safe to call with NULL.
 * Destroying the context does not destroy the associated stream.
 *
 * # Parameters
 * - `context`: Context instance to destroy. Can be NULL.
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_batch_enhancer_stream_context_create` when non-NULL.
 * - Real-time safe, unless the stream was already destroyed: then releasing
 *   the last context frees memory.
 * - Thread-safe with calls that use other contexts.
 * - Do not use the same context from another thread while this call is
 *   active.
 */
void aic_batch_enhancer_stream_context_destroy(struct AicBatchEnhancerStreamContext *context);

/**
 * Modifies an enhancement parameter.
 *
 * All parameters can be changed during audio processing.
 * This function can be called from any thread.
 *
 * This operates on the stream associated with the provided context.
 *
 * The parameter change applies from the next submission on. For already submitted blocks,
 * the previous parameter value is used.
 *
 * # Parameters
 * - `context`: Stream context instance. Must not be NULL.
 * - `parameter`: Parameter to modify.
 * - `value`: New parameter value. See parameter documentation for ranges.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Parameter updated successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` is NULL
 * - `AIC_ERROR_CODE_INVALID_OPERATION`: `parameter` is not a valid value
 * - `AIC_ERROR_CODE_PARAMETER_OUT_OF_RANGE`: Value outside valid range
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_batch_enhancer_stream_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - Do not destroy the context while this call is active.
 */
AicErrorCode aic_batch_enhancer_stream_context_set_parameter(const struct AicBatchEnhancerStreamContext *context,
                                                             AicEnhancerParameter parameter,
                                                             float value);

/**
 * Retrieves the current value of a parameter.
 *
 * This function can be called from any thread.
 *
 * This queries the stream associated with the provided context.
 *
 * # Parameters
 * - `context`: Stream context instance. Must not be NULL.
 * - `parameter`: Parameter to query.
 * - `value`: Receives the current parameter value. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Parameter retrieved successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` or `value` is NULL
 * - `AIC_ERROR_CODE_INVALID_OPERATION`: `parameter` is not a valid value
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_batch_enhancer_stream_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - The `value` output pointer must be valid, writable, and not aliased.
 * - Do not destroy the context while this call is active.
 */
AicErrorCode aic_batch_enhancer_stream_context_get_parameter(const struct AicBatchEnhancerStreamContext *context,
                                                             AicEnhancerParameter parameter,
                                                             float *value);

/**
 * Returns the delay applied to the audio in samples for the current audio configuration.
 *
 * This value includes algorithmic processing delay and internal audio buffering.
 * The audio received by `aic_batch_enhancer_stream_receive` is this many samples behind its input.
 * It does not include execution time or time spent waiting for the application to call
 * `aic_batch_enhancer_run` or `aic_batch_enhancer_stream_receive`.
 * Use this value to synchronize enhanced audio with other streams or to implement
 * delay compensation in the application.
 *
 * This queries the stream associated with the provided context.
 *
 * **Delay behavior:**
 * - **Before initialization:** Returns the base processing delay using the stream's
 *   optimal block size at its native sample rate
 * - **After initialization:** Returns the actual delay for the configured audio format,
 *   including any additional buffering introduced by a non-optimal block size
 *
 * **Important:** After initialization, the delay value is expressed in samples at the sample rate
 * configured during `aic_batch_enhancer_stream_initialize`. To convert to time units:
 * `delay_ms = (delay_samples * 1000) / sample_rate`
 *
 * **Note:** Using a block size different from the optimal value returned by
 * `aic_model_get_optimal_block_size` will increase the delay beyond the stream's base latency.
 *
 * # Parameters
 * - `context`: Stream context instance. Must not be NULL.
 * - `delay`: Receives the delay in samples. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Delay retrieved successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` or `delay` is NULL
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_batch_enhancer_stream_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - The `delay` output pointer must be valid, writable, and not aliased.
 * - Do not destroy the context while this call is active.
 */
AicErrorCode aic_batch_enhancer_stream_context_get_audio_delay(const struct AicBatchEnhancerStreamContext *context,
                                                               size_t *delay);

/**
 * Requests a reset of internal processing state and buffers before the next processing call.
 *
 * The reset applies at the next submission, after the submitted block, if any,
 * has been received.
 *
 * Reset does not cancel a submitted block. Receive or await its result and discard
 * it when interrupting or seeking the stream. Discard queued output before resuming.
 *
 * For a clean stream boundary, stop submitting audio, wait for in-flight processing
 * to finish, reset, discard any queued output, and then resume processing.
 * The stream stays initialized and retains its configured settings.
 *
 * # Parameters
 * - `context`: Stream context instance to reset. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Reset requested successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` is NULL
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_batch_enhancer_stream_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - Do not destroy the context while this call is active.
 */
AicErrorCode aic_batch_enhancer_stream_context_reset(const struct AicBatchEnhancerStreamContext *context);

/**
 * Creates a new handover detector instance from a handover model.
 *
 * Multiple handover detector instances can be created to process different audio streams simultaneously.
 *
 * The same `AicModel` handle may be passed to this function more than once:
 * each call creates an independent detector that shares the underlying model data
 * internally.
 *
 * # Parameters
 * - `detector`: Receives the handle to the newly created handover detector. Must not be NULL.
 * - `model`: Handle to the model instance to process. Must not be NULL.
 * - `license_key`: Null-terminated license key. Must not be NULL.
 * - `otel_config`: Optional pointer to OpenTelemetry configuration.
 *    If non-NULL, telemetry will be sent according to the provided configuration.
 *    Otherwise it will be configured according to the runtime environment.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Handover detector created successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `detector` or `model` or `license_key` is NULL
 * - `AIC_ERROR_CODE_LICENSE_FORMAT_INVALID`: License key format is incorrect
 * - `AIC_ERROR_CODE_LICENSE_VERSION_UNSUPPORTED`: License version is not compatible with the SDK version
 * - `AIC_ERROR_CODE_LICENSE_EXPIRED`: License key has expired
 * - `AIC_ERROR_CODE_MODEL_TYPE_UNSUPPORTED`: The model is not a handover model
 * - `AIC_ERROR_CODE_INTERNAL_ERROR`: An internal SDK error occurred. This is a bug.
 *   Consider reporting the error to the ai-coustics team.
 *
 * # Safety
 * - This function allocates memory. Avoid calling it from real-time audio threads.
 * - The `detector` output pointer must be valid, writable, and not aliased.
 * - The `model` pointer must point to a valid `AicModel`.
 * - The `model`'s backing buffer/file must outlive the `detector` object.
 * - `license_key` must point to a valid null-terminated string.
 * - If non-NULL, `otel_config` must point to a valid `AicOtelConfig`.
 */
AicErrorCode aic_handover_detector_create(struct AicHandoverDetector **detector,
                                          const AicModel *model,
                                          const char *license_key,
                                          const AicOtelConfig *otel_config);

/**
 * Releases all resources associated with a handover detector instance.
 *
 * After calling this function, the handover detector handle becomes invalid.
 * This function is safe to call with NULL.
 *
 * # Lifetime and ownership
 * The `detector` holds a shared reference to the model data, so it can be destroyed
 * independently of the model handle, in any order.
 * Destroying it releases that reference.
 *
 * # Parameters
 * - `detector`: Handover detector instance to destroy. Can be NULL.
 *
 * # Safety
 * - The `detector` pointer must have been created by `aic_handover_detector_create` when non-NULL.
 * - This function is not real-time safe. It deallocates memory and may wait for telemetry shutdown.
 * - This function is not thread-safe. Ensure no other threads are using the
 *   handover detector while it is being destroyed.
 */
void aic_handover_detector_destroy(struct AicHandoverDetector *detector);

/**
 * Configures the handover detector for a specific audio format.
 *
 * This function must be called before processing any audio.
 *
 * If initialization fails, the detector is left uninitialized. A successful
 * initialization must be completed before processing audio again.
 *
 * Successful reinitialization clears the audio buffers, model state, and published predictions.
 * The configured detection threshold is retained.
 *
 * For the most frequent prediction updates, use the sample rate and block size returned by
 * `aic_model_get_optimal_sample_rate` and `aic_model_get_optimal_block_size`.
 *
 * # Parameters
 * - `detector`: Handover detector instance to configure. Must not be NULL.
 * - `sample_rate`: Audio sample rate in Hz (8000 - 192000).
 * - `block_size`: Number of samples per process call (the maximum, if `variable_block_size` is `true`).
 * - `variable_block_size`: If `true`, permits shorter calls at the cost of extra buffering
 *   before new predictions are published; calls larger than `block_size` are always rejected.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Configuration accepted
 * - `AIC_ERROR_CODE_NULL_POINTER`: `detector` is NULL
 * - `AIC_ERROR_CODE_AUDIO_CONFIG_UNSUPPORTED`: Configuration is not supported
 * - `AIC_ERROR_CODE_INTERNAL_ERROR`: An internal SDK error occurred. This is a bug.
 *   Consider reporting the error to the ai-coustics team.
 *
 * # Safety
 * - The `detector` pointer must have been created by `aic_handover_detector_create`.
 * - This function allocates memory. Avoid calling it from real-time audio threads.
 * - This function is not thread-safe. Ensure no other threads are using the
 *   handover detector during initialization.
 */
AicErrorCode aic_handover_detector_initialize(struct AicHandoverDetector *detector,
                                              uint32_t sample_rate,
                                              size_t block_size,
                                              bool variable_block_size);

/**
 * Processes the provided mono audio block and updates the handover detector prediction.
 *
 * This function does not modify the input audio block.
 *
 * Read the detection result through `aic_handover_detector_context_is_handover_detected`
 * and the raw probability through `aic_handover_detector_context_get_raw_handover_probability`.
 *
 * If any completed model frame detects a handover, a detection remains pending until
 * read or reset. Multiple detections before a read are combined into one result.
 *
 * The raw probability is the last completed frame's value.
 *
 * # Parameters
 * - `detector`: Initialized handover detector instance. Must not be NULL.
 * - `audio_ptr`: Pointer to a mono audio block of `audio_len` samples. Must not be NULL.
 * - `audio_len`: Number of samples in the block (must match `block_size` from initialization,
 *   or if `variable_block_size` was enabled, must be ≤ `block_size`).
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Audio processed successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `detector` or `audio_ptr` is NULL
 * - `AIC_ERROR_CODE_NOT_INITIALIZED`: Handover detector has not been initialized
 * - `AIC_ERROR_CODE_AUDIO_CONFIG_MISMATCH`: Block size mismatch
 * - `AIC_ERROR_CODE_PROCESSING_NOT_ALLOWED`: Processing is not allowed because the SDK key was not authorized or usage reporting failed.
 * - `AIC_ERROR_CODE_INTERNAL_ERROR`: An internal SDK error occurred. This is a bug.
 *   Consider reporting the error to the ai-coustics team.
 *
 * # Safety
 * - The `detector` pointer must have been created by `aic_handover_detector_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - This function is not thread-safe. Do not use the detector handle from another
 *   thread while this call is active. Its context APIs may be called concurrently.
 * - `audio_ptr` must point to `audio_len` valid, initialized samples and remain
 *   readable for the duration of this call.
 */
AicErrorCode aic_handover_detector_process(struct AicHandoverDetector *detector,
                                           const float *audio_ptr,
                                           size_t audio_len);

/**
 * Terminates the telemetry session associated with this handover detector.
 *
 * Once the request has been handled, the handover detector is no longer allowed to process audio.
 *
 * This function is meant to be used in lifecycle management events.
 * A telemetry session is automatically stopped when a handover detector is destroyed.
 *
 * However, in cases where this SDK is integrated with languages with automatic
 * memory management, object deallocation could be delayed - for example, until the
 * garbage collector runs. Use this function to start termination on demand.
 *
 * This function blocks until the telemetry session is terminated, unless another
 * session is still alive. In that case, this function returns early and termination
 * happens asynchronously. The wait depends on all active SDK telemetry sessions,
 * including sessions belonging to other processor types.
 *
 * After termination, processing cannot be restarted. Create a new handover detector to process audio again.
 *
 * # Parameters
 * - `detector`: Handover detector instance. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Termination requested successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `detector` is NULL
 *
 * # Safety
 * - The `detector` pointer must have been created by `aic_handover_detector_create`.
 * - This function is not real-time safe. It may block until the session is terminated.
 * - This function is not thread-safe. Ensure no other threads are using the
 *   handover detector while this call is active.
 */
AicErrorCode aic_handover_detector_terminate_session(struct AicHandoverDetector *detector);

/**
 * Creates a handover detector context handle for thread-safe control APIs.
 *
 * Handover detection works automatically as `aic_handover_detector_process` processes audio.
 * All context handles created from a given detector share its parameters and predictions.
 *
 * **Important:** If the backing detector is destroyed, the context will stop
 * producing new data. It is safe to destroy the detector without destroying the context.
 *
 * # Parameters
 * - `context`: Receives the handover detector context handle. Must not be NULL.
 * - `detector`: Handover detector instance to use as data source. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Context handle created successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` or `detector` is NULL
 *
 * # Safety
 * - Real-time safe: Can be called from audio processing threads.
 * - The `context` output pointer must be valid, writable, and not aliased.
 * - The `detector` pointer must point to a valid `AicHandoverDetector`.
 * - Do not call this while a function that is not thread-safe, such as
 *   `aic_handover_detector_process`, uses the handover detector. Existing context handles may be used concurrently.
 */
AicErrorCode aic_handover_detector_context_create(struct AicHandoverDetectorContext **context,
                                                  const struct AicHandoverDetector *detector);

/**
 * Releases a handover detector context handle.
 *
 * **Important:** This does **NOT** destroy the backing handover detector.
 * `aic_handover_detector_destroy` must be called separately.
 *
 * After calling this function, the context handle becomes invalid.
 * This function is safe to call with NULL.
 *
 * # Parameters
 * - `context`: Handover detector context instance. Can be NULL.
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_handover_detector_context_create` when non-NULL.
 * - Real-time safe, unless the handover detector was already destroyed: then releasing
 *   the last context handle frees memory.
 * - Thread-safe with calls that use other handover detector context handles.
 * - Do not use the same context handle from another thread while this call is
 *   active.
 */
void aic_handover_detector_context_destroy(struct AicHandoverDetectorContext *context);

/**
 * Clears published predictions immediately and requests a stream, model, and
 * detector reset before the next processing call.
 *
 * Reset does not wait for or cancel an in-flight processing call. That call may
 * publish pre-reset predictions after reset returns. Ignore those predictions until
 * a subsequent processing call has handled the reset and completed.
 *
 * For a clean stream boundary when interrupting or seeking, stop submitting audio,
 * wait for in-flight processing to finish, reset, and then resume processing.
 * The handover detector stays initialized and retains its configured settings.
 *
 * # Parameters
 * - `context`: Handover detector context instance to reset. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Reset requested successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` is NULL
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_handover_detector_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - Do not destroy the context handle while this call is active.
 */
AicErrorCode aic_handover_detector_context_reset(const struct AicHandoverDetectorContext *context);

/**
 * Returns the handover prediction delay in samples for the current audio configuration.
 *
 * This value includes input reblocking, STFT, and model lookahead. The model's
 * minimum detection duration additionally affects decision timing and is not
 * included in this value. The detection result combines all events in a processing
 * call and does not provide an exact event timestamp within the block.
 *
 * This delay is not applied to the audio: `aic_handover_detector_process` leaves
 * its input buffer untouched.
 *
 * **Delay behavior:**
 * - **Before initialization:** Returns the base processing delay using the model's
 *   optimal block size at its native sample rate
 * - **After initialization:** Returns the prediction delay at the initialized
 *   sample rate, including input-buffering latency for the configured block size
 *
 * **Important:** After initialization, the delay value is expressed in samples at
 * the sample rate configured during `aic_handover_detector_initialize`. To convert
 * to time units: `delay_ms = (delay_samples * 1000) / sample_rate`
 *
 * **Note:** Using a block size different from the optimal value returned by
 * `aic_model_get_optimal_block_size`, or enabling variable block sizes, can add
 * input-buffering latency before a new prediction is published. That latency is
 * included in the reported delay.
 *
 * # Parameters
 * - `context`: Handover detector context instance. Must not be NULL.
 * - `delay`: Receives the delay in samples. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Delay retrieved successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` or `delay` is NULL
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_handover_detector_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - The `delay` output pointer must be valid, writable, and not aliased.
 * - Do not destroy the context handle while this call is active.
 */
AicErrorCode aic_handover_detector_context_get_prediction_delay(const struct AicHandoverDetectorContext *context,
                                                                size_t *delay);

/**
 * Replaces the bearer token on a running handover detector.
 *
 * Use this when your license key is a JWT and needs to be refreshed
 * before it expires. Calling this with a renewed token lets you stay authenticated
 * without tearing down and recreating the handover detector: audio processing continues
 * uninterrupted, the context handle stays valid, and the new token is used for all
 * subsequent authentication against the ai-coustics backend.
 *
 * In-place updates are only supported when both the originally configured key and
 * the new token are JWTs. Other license types cannot be swapped in this way.
 *
 * On any error the call is a no-op: the previously active token remains in use and
 * the telemetry session is unaffected (no backoff, no interruption to processing).
 *
 * On success the swap is applied immediately and is **not** gated on backend
 * acceptance. The token is validated locally for format only; if the backend later
 * rejects it (e.g. expired or revoked), the SDK retries it under backoff rather than
 * rolling back to the prior token, and audio processing is eventually disabled if no
 * accepted token arrives in time. Supplying a known-good token via this call during
 * that window recovers the session.
 *
 * Safe to call concurrently with `aic_handover_detector_process` on the originating handover detector.
 *
 * # Parameters
 * - `context`: Handover detector context instance. Must not be NULL.
 * - `token`: Null-terminated string containing the new JWT. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Token replaced successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` or `token` is NULL
 * - `AIC_ERROR_CODE_LICENSE_FORMAT_INVALID`: New token could not be parsed; the existing token stays in use
 * - `AIC_ERROR_CODE_TOKEN_UPDATE_UNSUPPORTED`: The original or new key does not support in-place updates; the existing token stays in use
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_handover_detector_context_create`.
 * - This function is not real-time safe. It locks a mutex and allocates memory.
 * - Thread-safe: Can be called from any thread.
 * - Do not destroy the context handle while this call is active.
 * - `token` must point to a valid null-terminated string.
 */
AicErrorCode aic_handover_detector_context_update_bearer_token(const struct AicHandoverDetectorContext *context,
                                                               const char *token);

/**
 * Reports if a handover event was detected.
 *
 * The result is true if at least one handover event was detected by a successful
 * `aic_handover_detector_process` call since the last read or reset.
 *
 * Resetting or reinitializing the detector clears detected events.
 *
 * Reading a handover event clears the detection, i.e. after reading `true`, a subsequent
 * read will return `false` if no new event has been detected by the process function.
 *
 * Concurrent readers compete to consume the same pending detection, i.e. it is not
 * broadcast to every reader.
 *
 * If the backing detector stops being processed or is destroyed, the context stops
 * receiving new predictions. Any pending detection remains available until read or reset.
 *
 * # Latency
 * The processing delay is reported by `aic_handover_detector_context_get_prediction_delay`.
 * The model's minimum detection duration adds a further wait before detection.
 * A true result indicates at least one event occurred, without an event count or timestamp.
 *
 * # Parameters
 * - `context`: Handover detector context instance. Must not be NULL.
 * - `value`: Receives whether a handover detection was pending. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Prediction retrieved successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` or `value` is NULL
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_handover_detector_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - The `value` output pointer must be valid, writable, and not aliased.
 * - Do not destroy the context handle while this call is active.
 */
AicErrorCode aic_handover_detector_context_is_handover_detected(const struct AicHandoverDetectorContext *context,
                                                                bool *value);

/**
 * Returns the last completed model frame's raw handover probability.
 *
 * The prediction is initially 0.0. It is updated as audio is processed through
 * `aic_handover_detector_process`. Resetting or reinitializing the detector clears the prediction.
 * Calls completing no model frames leave it unchanged.
 *
 * In contrast to `aic_handover_detector_context_is_handover_detected`, this value
 * is the model's direct prediction, without thresholding or duration checks.
 * It is not averaged or clamped. A low value can accompany a true detection result
 * if a frame in this or an earlier processing call detected a handover.
 *
 * # Latency
 * The processing delay is reported by `aic_handover_detector_context_get_prediction_delay`.
 * The minimum detection duration does not affect the raw probability.
 *
 * If the backing detector stops being processed or is destroyed, the context stops
 * receiving new predictions. Its last prediction remains available until reset.
 *
 * # Parameters
 * - `context`: Handover detector context instance. Must not be NULL.
 * - `value`: Receives the handover detector prediction. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Prediction retrieved successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` or `value` is NULL
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_handover_detector_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - The `value` output pointer must be valid, writable, and not aliased.
 * - Do not destroy the context handle while this call is active.
 */
AicErrorCode aic_handover_detector_context_get_raw_handover_probability(const struct AicHandoverDetectorContext *context,
                                                                        float *value);

/**
 * Modifies a handover detector parameter.
 *
 * All parameters can be changed during audio processing.
 * This function can be called from any thread.
 *
 * # Parameters
 * - `context`: Handover detector context instance. Must not be NULL.
 * - `parameter`: Parameter to modify.
 * - `value`: New parameter value. See parameter documentation for ranges.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Parameter updated successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` is NULL
 * - `AIC_ERROR_CODE_INVALID_OPERATION`: `parameter` is not a valid value
 * - `AIC_ERROR_CODE_PARAMETER_OUT_OF_RANGE`: Value outside valid range
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_handover_detector_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - Do not destroy the context handle while this call is active.
 */
AicErrorCode aic_handover_detector_context_set_parameter(const struct AicHandoverDetectorContext *context,
                                                         AicHandoverDetectorParameter parameter,
                                                         float value);

/**
 * Retrieves the current value of a parameter.
 *
 * This function can be called from any thread.
 *
 * # Parameters
 * - `context`: Handover detector context instance. Must not be NULL.
 * - `parameter`: Parameter to query.
 * - `value`: Receives the current parameter value. Must not be NULL.
 *
 * # Returns
 * - `AIC_ERROR_CODE_SUCCESS`: Parameter retrieved successfully
 * - `AIC_ERROR_CODE_NULL_POINTER`: `context` or `value` is NULL
 * - `AIC_ERROR_CODE_INVALID_OPERATION`: `parameter` is not a valid value
 *
 * # Safety
 * - The `context` pointer must have been created by `aic_handover_detector_context_create`.
 * - Real-time safe: Can be called from audio processing threads.
 * - Thread-safe: Can be called from any thread.
 * - The `value` output pointer must be valid, writable, and not aliased.
 * - Do not destroy the context handle while this call is active.
 */
AicErrorCode aic_handover_detector_context_get_parameter(const struct AicHandoverDetectorContext *context,
                                                         AicHandoverDetectorParameter parameter,
                                                         float *value);

#ifdef __cplusplus
}  // extern "C"
#endif  // __cplusplus

#endif  /* AIC_EXPERIMENTAL_H */
