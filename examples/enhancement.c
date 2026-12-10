#include "aic.h"

#include <stdio.h>
#include <stdlib.h>

static int print_error(enum AicErrorCode result) {
  switch (result) {
  case AIC_ERROR_CODE_LICENSE_FORMAT_INVALID:
    printf("Invalid license key: check AIC_SDK_LICENSE.\n");
    return 1;
  case AIC_ERROR_CODE_LICENSE_VERSION_UNSUPPORTED:
    printf("Unsupported license version: update the SDK or license key.\n");
    return 1;
  case AIC_ERROR_CODE_LICENSE_EXPIRED:
    printf("License expired: renew AIC_SDK_LICENSE.\n");
    return 1;
  case AIC_ERROR_CODE_PROCESSING_NOT_ALLOWED:
    printf("Processing not allowed: check AIC_SDK_LICENSE/network.\n");
    return 1;
  default:
    return 0;
  }
}

int main(int argc, char *argv[]) {
  if (argc < 2) {
    printf("Usage: %s <path/to/model.aicmodel>\n", argv[0]);
    return 1;
  }

  const char *model_path = argv[1];
  printf("Using model: %s\n", model_path);

  // Display library version
  printf("Library version: %s\n", aic_get_sdk_version());
  printf("Compatible model version: %u\n", aic_get_compatible_model_version());

  // Get license key from environment variable
  const char *license = getenv("AIC_SDK_LICENSE");
  if (!license) {
    printf("Error: AIC_SDK_LICENSE environment variable not set\n");
    printf("Please set it with: export AIC_SDK_LICENSE=your_license_key\n");
    return 1;
  }

  // Model creation from file
  struct AicModel  *model        = NULL;
  enum AicErrorCode model_result = aic_model_create_from_file(&model, model_path);
  if (model_result != AIC_ERROR_CODE_SUCCESS) {
    printf("Model creation failed with error: %d\n", model_result);
    return 1;
  }

  // Enhancer creation with license key
  struct AicEnhancer *enhancer        = NULL;
  enum AicErrorCode   enhancer_result = aic_enhancer_create(&enhancer, model, license, NULL);
  if (enhancer_result != AIC_ERROR_CODE_SUCCESS) {
    if (!print_error(enhancer_result)) {
      printf("Enhancer creation failed with error: %d\n", enhancer_result);
    }
    aic_model_destroy(model);
    return 1;
  }

  // Get optimal settings
  uint32_t sample_rate;
  size_t   block_size;
  if (aic_model_get_optimal_sample_rate(model, &sample_rate) != AIC_ERROR_CODE_SUCCESS) {
    printf("Failed to read optimal sample rate\n");
    aic_enhancer_destroy(enhancer);
    aic_model_destroy(model);
    return 1;
  }
  if (aic_model_get_optimal_block_size(model, sample_rate, &block_size) != AIC_ERROR_CODE_SUCCESS) {
    printf("Failed to read optimal block size\n");
    aic_enhancer_destroy(enhancer);
    aic_model_destroy(model);
    return 1;
  }
  printf("Optimal sample rate: %u Hz\n", sample_rate);
  printf("Optimal block size: %zu\n", block_size);

  // Initialize with basic audio config
  if (aic_enhancer_initialize(enhancer, sample_rate, block_size, false) != AIC_ERROR_CODE_SUCCESS) {
    printf("Enhancer initialization failed\n");
    aic_enhancer_destroy(enhancer);
    aic_model_destroy(model);
    return 1;
  }

  // Optional energy VAD: reuse this enhancer's enhanced signal without a dedicated VAD model.
  struct AicEnergyVadContext *energy_vad = NULL;
  if (aic_energy_vad_context_create(&energy_vad, enhancer) != AIC_ERROR_CODE_SUCCESS) {
    printf("Energy VAD context creation failed\n");
    aic_enhancer_destroy(enhancer);
    aic_model_destroy(model);
    return 1;
  }

  // Test audio processing
  float *audio_buffer = (float *) calloc(block_size, sizeof(float));
  if (!audio_buffer) {
    printf("Audio buffer allocation failed\n");
    aic_energy_vad_context_destroy(energy_vad);
    aic_enhancer_destroy(enhancer);
    aic_model_destroy(model);
    return 1;
  }

  enum AicErrorCode process_result = aic_enhancer_process(enhancer, audio_buffer, block_size);

  if (process_result != AIC_ERROR_CODE_SUCCESS) {
    if (!print_error(process_result)) {
      printf("Audio processing failed with error: %d\n", process_result);
    }
    free(audio_buffer);
    aic_energy_vad_context_destroy(energy_vad);
    aic_enhancer_destroy(enhancer);
    aic_model_destroy(model);
    return 1;
  } else {
    printf("Audio processing succeeded\n");
  }

  bool speech_detected = false;
  if (aic_energy_vad_context_is_speech_detected(energy_vad, &speech_detected) ==
      AIC_ERROR_CODE_SUCCESS) {
    printf("Speech detected: %s\n", speech_detected ? "yes" : "no");
  }

  // Enhancer context handle for thread-safe control APIs
  struct AicEnhancerContext *enhancer_context = NULL;
  enum AicErrorCode          enhancer_context_result =
      aic_enhancer_context_create(&enhancer_context, enhancer);
  if (enhancer_context_result != AIC_ERROR_CODE_SUCCESS) {
    printf("Enhancer context creation failed with error: %d\n", enhancer_context_result);
    free(audio_buffer);
    aic_energy_vad_context_destroy(energy_vad);
    aic_enhancer_destroy(enhancer);
    aic_model_destroy(model);
    return 1;
  }

  // Test reset functionality
  if (aic_enhancer_context_reset(enhancer_context) == AIC_ERROR_CODE_SUCCESS) {
    printf("Enhancer reset succeeded\n");
  }

  // Test parameter setting and getting
  if (aic_enhancer_context_set_parameter(enhancer_context, AIC_ENHANCER_PARAMETER_ENHANCEMENT_LEVEL,
                                         0.7f) == AIC_ERROR_CODE_SUCCESS) {
    printf("Enhancement parameter set successfully\n");

    float value;
    if (aic_enhancer_context_get_parameter(enhancer_context,
                                           AIC_ENHANCER_PARAMETER_ENHANCEMENT_LEVEL,
                                           &value) == AIC_ERROR_CODE_SUCCESS) {
      printf("Enhancement level: %f\n", value);
    }
  }

  // Get the delay applied to the audio
  uintptr_t delay;
  if (aic_enhancer_context_get_audio_delay(enhancer_context, &delay) == AIC_ERROR_CODE_SUCCESS) {
    printf("Audio delay: %zu samples\n", delay);
  }

  // Clean up
  free(audio_buffer);
  aic_energy_vad_context_destroy(energy_vad);
  aic_enhancer_context_destroy(enhancer_context);
  aic_enhancer_destroy(enhancer);
  aic_model_destroy(model);
  printf("All tests completed\n");
  return 0;
}
