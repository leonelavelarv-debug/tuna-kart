# Inventario: WiiCompiled → Tuna

Fuente: `third_party/wiicompiled` (commit 0fba60e) (345 archivos del runtime).

## Encabezados de Aurora, Dolphin (API GX de Aurora) y SDL3 (51)

- `src/hle/gx/gx_internal.h`: `dolphin/gx/GXBump.h`, `dolphin/gx/GXCull.h`, `dolphin/gx/GXDispList.h`, `dolphin/gx/GXExtra.h`, `dolphin/gx/GXFifo.h`, `dolphin/gx/GXFrameBuffer.h`, `dolphin/gx/GXGeometry.h`, `dolphin/gx/GXGet.h`, `dolphin/gx/GXLighting.h`, `dolphin/gx/GXManage.h`, `dolphin/gx/GXPixel.h`, `dolphin/gx/GXTev.h`, `dolphin/gx/GXTexture.h`, `dolphin/gx/GXTransform.h`, `dolphin/gx/GXVert.h`
- `src/settings_overlay.cpp`: `SDL3/SDL_dialog.h`, `SDL3/SDL_error.h`, `SDL3/SDL_mouse.h`, `SDL3/SDL_scancode.h`
- `src/wii_remote_input.cpp`: `SDL3/SDL_log.h`, `SDL3/SDL_sensor.h`
- `src/platform/visionos/visionos_host.mm`: `SDL3/SDL.h`
- `include/audio_backend.h`: `SDL3/SDL_audio.h`
- `src/friend_code_keyboard.cpp`: `SDL3/SDL_clipboard.h`
- `include/controller_mapping_wizard.h, include/voice_chat.h, src/friend_code_keyboard.cpp …`: `SDL3/SDL_events.h`
- `include/controller_button_names.h, src/controller_mapping_wizard.cpp, src/hle/input/pad.cpp …`: `SDL3/SDL_gamepad.h`
- `src/physical_wheel.cpp`: `SDL3/SDL_haptic.h`
- `src/wii_remote_input.cpp, src/wiimote/wiimote_host.cpp, src/wiimote/wiimote_platform_unix.cpp …`: `SDL3/SDL_hidapi.h`
- `src/wii_remote_input.cpp, src/wiimote/wiimote_host.cpp`: `SDL3/SDL_hints.h`
- `src/audio_backend.cpp, src/physical_wheel.cpp`: `SDL3/SDL_init.h`
- `src/controller_mapping_wizard.cpp, src/physical_wheel.cpp, src/vr/openxr_input.cpp`: `SDL3/SDL_joystick.h`
- `src/motion_trick.cpp, src/physical_wheel.cpp, src/settings_overlay.cpp …`: `SDL3/SDL_keyboard.h`
- `src/main.cpp, src/platform/visionos/visionos_host.mm`: `SDL3/SDL_main.h`
- `src/controller_mapping_wizard.cpp`: `SDL3/SDL_platform.h`
- `src/physical_wheel.cpp, src/vr/openxr_input.cpp`: `SDL3/SDL_stdinc.h`
- `src/vr/openxr_android.cpp`: `SDL3/SDL_system.h`
- `src/motion_trick.cpp, src/settings_overlay.cpp, src/wii_remote_input.cpp`: `SDL3/SDL_timer.h`
- `src/steam_input_layout.cpp`: `SDL3/SDL_video.h`
- `include/aurora_events.h, include/settings_overlay.h, include/vr/openxr_hand_mesh.h …`: `aurora/aurora.h`
- `src/vr/openxr_d3d12.cpp, tests/openxr_d3d12_replay_tests.cpp`: `aurora/d3d12_interop.h`
- `include/aurora_events.h, include/friend_code_keyboard.h, include/settings_overlay.h …`: `aurora/event.h`
- `src/hle/gx/gx_guest_write_hooks.cpp, src/hle/vi.cpp, src/main.cpp …`: `aurora/gfx.h`
- `src/hle/vi.cpp, src/main.cpp, src/settings_overlay.cpp`: `aurora/imgui.h`
- `src/vr/openxr_metal.mm`: `aurora/metal_interop.h`
- `src/hle/gx/gx_dynamic_aspect.h`: `aurora/render_size_limits.hpp`
- `src/vr/openxr_vulkan_direct.cpp`: `aurora/vulkan_direct_interop.h`
- `src/vr/openxr_vulkan.cpp`: `aurora/vulkan_interop.h`
- `src/vr/openxr_vulkan_win32.cpp, tests/openxr_d3d12_replay_tests.cpp`: `aurora/vulkan_win32_interop.h`
- `include/aurora_events.h, src/hle/gx/gx_copy.cpp, src/main.cpp`: `dolphin/gx/GXAurora.h`
- `include/controller_button_names.h, include/input_bindings.h, include/motion_trick.h …`: `dolphin/pad.h`
- `src/dynamic_aspect.cpp, src/hle/vi.cpp, src/main.cpp …`: `dolphin/vi.h`

## Funciones aurora_* (107)

Ventana, cuadro, VR, interop Vulkan/D3D12/Metal, imgui: se reemplazan por el frontend de Tuna o se eliminan.

- `src/settings_overlay.cpp`: `aurora_enable_vsync`, `aurora_get_backend`, `aurora_get_metalfx_status`, `aurora_get_present_timing`, `aurora_get_queued_pipeline_count`, `aurora_get_stereo_foveation`, `aurora_imgui_add_texture`, `aurora_imgui_set_stereo_badge`, `aurora_imgui_set_stereo_overlay`, `aurora_is_metalfx_spatial_supported`, `aurora_set_disable_copy_filter`, `aurora_set_display_mode`, `aurora_set_frame_interpolation_fps`, `aurora_set_metalfx_spatial`, `aurora_set_stereo_foveation`, `aurora_set_stereo_hud_screen`, `aurora_set_stereo_mirror_view`, `aurora_stereo_foveation_available`
- `src/vr/openxr_integration.cpp`: `aurora_get_frame_worker_native_thread_id`, `aurora_get_stereo_hud_screen_enabled`, `aurora_get_stereo_screen_aspects`, `aurora_notify_stereo_frame`, `aurora_quiesce_frame_worker`, `aurora_request_pipeline_cache_store`, `aurora_set_pipeline_cache_idle_store`, `aurora_set_stereo_frame_interpolation`, `aurora_set_stereo_frame_provider`, `aurora_set_stereo_motion_logging`, `aurora_set_stereo_multiview`, `aurora_set_stereo_panel_layer`, `aurora_set_stereo_single_pass_eyes`, `aurora_set_stereo_skip_copy_clears`, `aurora_set_stereo_stop_at_display_copy`, `aurora_stereo_multiview_available`
- `src/hle/vi.cpp`: `aurora_end_frame`, `aurora_end_frame_ex`, `aurora_imgui_host_frame_end`, `aurora_report_producer_paced`, `aurora_set_present_schedule`, `aurora_set_stereo_cockpit_item`, `aurora_set_stereo_local_player_count`, `aurora_set_stereo_scene_anchor`, `aurora_set_stereo_scene_anchor_scaled`, `aurora_set_stereo_scene_view`
- `src/vr/openxr_vulkan_direct.cpp`: `aurora_vulkan_direct_available`, `aurora_vulkan_direct_cancel`, `aurora_vulkan_direct_configure`, `aurora_vulkan_direct_disable`, `aurora_vulkan_direct_enable`, `aurora_vulkan_direct_forget_targets`, `aurora_vulkan_direct_get_handles`, `aurora_vulkan_direct_set_targets`
- `src/vr/openxr_d3d12.cpp, tests/openxr_d3d12_replay_tests.cpp`: `aurora_d3d12_cancel_stereo_targets`, `aurora_d3d12_disable_stereo_bridge`, `aurora_d3d12_enable_stereo_bridge`, `aurora_d3d12_forget_stereo_targets`, `aurora_d3d12_get_native_handles`, `aurora_d3d12_set_stereo_targets_with_panel`
- `src/vr/openxr_metal.mm`: `aurora_metal_cancel_stereo_targets`, `aurora_metal_disable_stereo_bridge`, `aurora_metal_enable_stereo_bridge`, `aurora_metal_forget_stereo_targets`, `aurora_metal_get_native_handles`, `aurora_metal_set_stereo_targets_with_panel`
- `src/main.cpp`: `aurora_set_frame_log_callback`, `aurora_set_frame_worker_wait_callback`, `aurora_set_gx_deindex_vertices`, `aurora_set_gx_geometry_cache_mb`, `aurora_set_gx_native_vertex_input`, `aurora_set_host_event_pump`
- `src/vr/openxr_vulkan.cpp`: `aurora_vulkan_cancel_stereo_targets`, `aurora_vulkan_disable_stereo_bridge`, `aurora_vulkan_enable_stereo_bridge`, `aurora_vulkan_forget_stereo_buffers`, `aurora_vulkan_get_native_handles`, `aurora_vulkan_set_stereo_targets_with_panel`
- `src/vr/openxr_vulkan_win32.cpp`: `aurora_vulkan_win32_cancel`, `aurora_vulkan_win32_disable`, `aurora_vulkan_win32_enable`, `aurora_vulkan_win32_forget_targets`, `aurora_vulkan_win32_set_targets_with_panel`
- `src/hle/gx/gx_model_visibility.cpp`: `aurora_clear_hidden_model_arrays`, `aurora_hidden_model_draw_count`, `aurora_hide_model_array`
- `src/hle/gx/gx_native_wheel.cpp`: `aurora_clear_native_wheel_vertices`, `aurora_native_wheel_draw_count`, `aurora_set_native_wheel_vertices`
- `tests/openxr_d3d12_replay_tests.cpp`: `aurora_d3d12_set_stereo_targets`, `aurora_vulkan_win32_lock_queue`, `aurora_vulkan_win32_unlock_queue`
- `src/vr/openxr_vulkan_win32.cpp, tests/openxr_d3d12_replay_tests.cpp`: `aurora_vulkan_win32_configure`, `aurora_vulkan_win32_get_handles`
- `include/aurora_events.h, include/vr/openxr_integration.h, src/hle/vi.cpp`: `aurora_begin_frame`
- `include/vr/openxr_integration.h`: `aurora_end_frame_tagged`
- `include/aurora_events.h, src/settings_overlay.cpp`: `aurora_get_display_mode`
- `src/hle/vi.cpp, src/vr/openxr_integration.cpp`: `aurora_get_stereo_frame_interpolation`
- `src/steam_input_layout.cpp`: `aurora_get_window`
- `src/hle/vi.cpp, src/main.cpp`: `aurora_imgui_host_frame_begin`
- `include/vr/openxr_d3d12.h, include/vr/openxr_integration.h, include/vr/openxr_metal.h …`: `aurora_initialize`
- `src/vr/mkw_vr_instrumentation.cpp`: `aurora_request_geometry_cache_clear`
- `src/vr/mkw_vr_first_person.cpp`: `aurora_set_cockpit_item_archive`
- `src/hle/gx/gx_guest_write_hooks.cpp`: `aurora_set_guest_write_hooks`
- `src/main.cpp, src/settings_overlay.cpp`: `aurora_set_skip_unready_pipelines`
- `include/vr/openxr_hand_mesh.h`: `aurora_set_vr_hand_mesh`
- `include/vr/openxr_d3d12.h, include/vr/openxr_integration.h, include/vr/openxr_vulkan_direct.h …`: `aurora_shutdown`
- `include/aurora_events.h, src/vr/openxr_integration.cpp`: `aurora_store_pipeline_caches`
- `include/aurora_events.h`: `aurora_update`

## Funciones GX de la API source-level (135)

Hoy van a Aurora. Con Tuna, el SDK GX original del juego (recompilado) escribe la FIFO y Tuna la interpreta.

- `src/hle/gx/gx_fifo.cpp`: `GXNormal3s16`, `GXNormal3s8`, `GXNormal3u16`, `GXNormal3u8`, `GXPosition2f32`, `GXPosition2s16`, `GXPosition2s8`, `GXPosition2u16`, `GXPosition2u8`, `GXPosition3s16`, `GXPosition3s8`, `GXPosition3u16`, `GXPosition3u8`, `GXTexCoord1f32`, `GXTexCoord1s16`, `GXTexCoord1s8`, `GXTexCoord1u16`, `GXTexCoord1u8`, `GXTexCoord2s16`, `GXTexCoord2s8`, `GXTexCoord2u16`, `GXTexCoord2u8`
- `src/hle/gx/gx_tev.cpp`: `GXSetNumTevStages`, `GXSetTevAlphaIn`, `GXSetTevAlphaOp`, `GXSetTevColor`, `GXSetTevColorIn`, `GXSetTevColorOp`, `GXSetTevColorS10`, `GXSetTevKAlphaSel`, `GXSetTevKColor`, `GXSetTevKColorSel`, `GXSetTevOp`, `GXSetTevOrder`, `GXSetTevSwapMode`, `GXSetTevSwapModeTable`
- `src/hle/gx/gx_pixel.cpp`: `GXSetAlphaUpdate`, `GXSetBlendMode`, `GXSetClipMode`, `GXSetCoPlanar`, `GXSetColorUpdate`, `GXSetCullMode`, `GXSetDither`, `GXSetDstAlpha`, `GXSetFog`, `GXSetPixelFmt`, `GXSetZCompLoc`, `GXSetZMode`, `GXSetZTexture`
- `src/hle/gx/gx_texture.cpp`: `GXDestroyTlutObj`, `GXInitTexObj`, `GXInitTexObjCI`, `GXInitTexObjData`, `GXInitTexObjLOD`, `GXInitTexObjUserData`, `GXInitTlutObj`, `GXInvalidateTexAll`, `GXLoadTexObj`, `GXLoadTlut`, `GXSetTexCoordBias`, `GXSetTexCoordScaleManually`
- `src/hle/gx/gx_transform.cpp`: `GXLoadNrmMtxImm`, `GXLoadPosMtxImm`, `GXLoadTexMtxImm`, `GXSetCurrentMtx`, `GXSetProjection`, `GXSetScissor`, `GXSetScissorBoxOffset`, `GXSetViewport`, `GXSetViewportJitter`, `GXSetZScaleOffset`
- `src/hle/gx/gx_lighting.cpp`: `GXInitLightAttn`, `GXInitLightColor`, `GXInitLightDir`, `GXInitLightPos`, `GXLoadLightObjImm`, `GXSetChanAmbColor`, `GXSetChanCtrl`, `GXSetChanMatColor`, `GXSetNumChans`
- `src/hle/gx/gx_copy.cpp`: `GXCopyTex`, `GXDestroyCopyTex`, `GXSetCopyFilter`, `GXSetDispCopyDst`, `GXSetDispCopyGamma`, `GXSetDispCopySrc`, `GXSetTexCopyDst`, `GXSetTexCopySrc`
- `src/hle/gx/gx_init.cpp`: `GXFlush`, `GXGetCPUFifo`, `GXInit`, `GXInitFifoBase`, `GXSaveCPUFifo`, `GXSetCPUFifo`, `GXSetGPFifo`
- `src/hle/gx/gx_indirect.cpp`: `GXSetIndTexCoordScale`, `GXSetIndTexMtx`, `GXSetIndTexOrder`, `GXSetNumIndStages`, `GXSetTevDirect`, `GXSetTevIndWarp`, `GXSetTevIndirect`
- `src/hle/gx/gx_vertex.cpp`: `GXClearVtxDesc`, `GXEnableTexOffsets`, `GXSetLineWidth`, `GXSetNumTexGens`, `GXSetPointSize`, `GXSetTexCoordGen2`
- `src/hle/gx/gx_dl.cpp, src/hle/gx/gx_fifo.cpp`: `GXApplyBPReg`, `GXCallDisplayList`, `GXColor3u8`, `GXColor4u8`, `GXMatrixIndex1u8`
- `src/hle/gx/gx_stubs.cpp`: `GXClearBoundingBox`, `GXPixModeSync`, `GXSetCopyClamp`, `GXSetDispCopyFrame2Field`
- `src/hle/gx/gx_internal.h`: `GXDestroyTexObj`, `GXInitTexObjTlut`, `GXTexObj`
- `src/hle/gx/gx_fifo.cpp, src/hle/gx/gx_vertex.cpp`: `GXNormal3f32`, `GXPosition3f32`, `GXTexCoord2f32`
- `src/hle/gx/gx_dl.cpp, src/hle/gx/gx_fifo.cpp, src/hle/gx/gx_vertex.cpp`: `GXBegin`, `GXEnd`
- `src/hle/gx/gx_dl.cpp`: `GXGetVtxDesc`, `GXSetSourceVtxDesc`
- `src/hle/gx/gx_dl.cpp, src/hle/gx/gx_stream_common.h, src/hle/gx/gx_vertex.cpp`: `GXSetVtxAttrFmt`, `GXSetVtxDesc`
- `src/dynamic_aspect.cpp, src/hle/gx/gx_copy.cpp, src/hle/vi.cpp`: `GXCopyDisp`
- `src/hle/gx/gx_copy.cpp, src/hle/gx/gx_stubs.cpp`: `GXDrawDone`
- `src/hle/gx/gx_copy.cpp, src/hle/gx/gx_objects.cpp, src/hle/gx/gx_texture.cpp`: `GXGetTexBufferSize`
- `src/hle/gx/gx_dl.cpp, src/hle/gx/gx_fifo.cpp, src/hle/gx/gx_internal.h`: `GXMarkFrameWork`
- `src/hle/gx/gx_pixel.cpp, src/hle/gx/gx_stream_common.h`: `GXSetAlphaCompare`
- `src/hle/gx/gx_dl.cpp, src/hle/gx/gx_stream_common.h`: `GXSetArray`

## Funciones del juego sobrescritas a mano (51)

- `GX_DEFERRED_OVERRIDE_VOID`: 51

- `src/hle/gx/gx_pixel.cpp`: 13
- `src/hle/gx/gx_tev.cpp`: 11
- `src/hle/gx/gx_vertex.cpp`: 8
- `src/hle/gx/gx_indirect.cpp`: 6
- `src/hle/gx/gx_init.cpp`: 4
- `src/hle/gx/gx_transform.cpp`: 3
- `src/hle/gx/gx_copy.cpp`: 3
- `src/hle/gx/gx_lighting.cpp`: 2
- `src/hle/gx/gx_texture.cpp`: 1

## Funciones SDL3 (101)

En KNULLI hay SDL2 (con el driver de video de la Mali): se portan a SDL2.

- `src/physical_wheel.cpp`: `SDL_CloseHaptic`, `SDL_GetJoystickGUID`, `SDL_GetJoystickHat`, `SDL_GetJoystickName`, `SDL_GetJoystickPath`, `SDL_GetJoystickSerial`, `SDL_GetJoystickType`, `SDL_GetNumJoystickButtons`, `SDL_GetNumJoystickHats`, `SDL_InitHapticRumble`, `SDL_IsJoystickHaptic`, `SDL_JoystickConnected`, `SDL_OpenHapticFromJoystick`, `SDL_PlayHapticRumble`, `SDL_RumbleJoystick`, `SDL_SetHapticGain`, `SDL_StopHapticRumble`
- `src/wii_remote_input.cpp`: `SDL_GamepadSensorEnabled`, `SDL_GetGamepadName`, `SDL_GetGamepadNameForID`, `SDL_GetGamepadPath`, `SDL_GetGamepadPathForID`, `SDL_GetGamepadProduct`, `SDL_GetGamepadProductForID`, `SDL_GetGamepadSerial`, `SDL_GetGamepadVendor`, `SDL_GetGamepadVendorForID`, `SDL_GetGamepads`, `SDL_GetTicks`, `SDL_SetLogOutputFunction`, `SDL_SetLogPriority`
- `src/settings_overlay.cpp`: `SDL_Delay`, `SDL_GetJoystickProductForID`, `SDL_GetJoystickVendorForID`, `SDL_GetMouseState`, `SDL_GetScancodeFromName`, `SDL_GetScancodeName`, `SDL_HideCursor`, `SDL_SetGamepadLED`, `SDL_ShowCursor`, `SDL_ShowOpenFolderDialog`
- `src/wiimote/wiimote_host.cpp`: `SDL_GetHint`, `SDL_hid_close`, `SDL_hid_device_change_count`, `SDL_hid_init`, `SDL_hid_open_path`, `SDL_hid_read_timeout`, `SDL_hid_write`
- `src/controller_mapping_wizard.cpp`: `SDL_AddGamepadMapping`, `SDL_GetGamepadMappingForID`, `SDL_GetJoystickGUIDForID`, `SDL_GetJoystickNameForID`, `SDL_GetPlatform`, `SDL_IsGamepad`
- `src/audio_backend.cpp`: `SDL_DestroyAudioStream`, `SDL_GetAudioStreamQueued`, `SDL_OpenAudioDeviceStream`, `SDL_PutAudioStreamData`, `SDL_ResumeAudioStreamDevice`, `SDL_SetAudioStreamGain`
- `src/vr/openxr_input.cpp`: `SDL_AttachVirtualJoystick`, `SDL_DetachVirtualJoystick`, `SDL_INIT_INTERFACE`, `SDL_SetJoystickVirtualAxis`, `SDL_SetJoystickVirtualButton`
- `src/controller_mapping_wizard.cpp, src/physical_wheel.cpp`: `SDL_GUIDToString`, `SDL_GetJoystickAxis`, `SDL_GetNumJoystickAxes`
- `src/motion_trick.cpp, src/wii_remote_input.cpp`: `SDL_GamepadHasSensor`, `SDL_GetGamepadSensorData`, `SDL_SetGamepadSensorEnabled`
- `src/wii_remote_input.cpp, src/wiimote/wiimote_host.cpp`: `SDL_SetHint`, `SDL_hid_enumerate`, `SDL_hid_free_enumeration`
- `src/controller_mapping_wizard.cpp, src/physical_wheel.cpp, src/vr/openxr_input.cpp`: `SDL_CloseJoystick`, `SDL_OpenJoystick`
- `src/vr/openxr_android.cpp`: `SDL_GetAndroidActivity`, `SDL_GetAndroidJNIEnv`
- `src/main.cpp`: `SDL_GetBasePath`, `SDL_main`
- `src/steam_input_layout.cpp`: `SDL_GetWindowFlags`, `SDL_GetWindowID`
- `src/audio_backend.cpp, src/physical_wheel.cpp`: `SDL_InitSubSystem`, `SDL_QuitSubSystem`
- `src/platform/visionos/visionos_host.mm`: `SDL_SetMainReady`, `SDL_WasInit`
- `src/friend_code_keyboard.cpp`: `SDL_GetClipboardText`
- `src/audio_backend.cpp, src/controller_mapping_wizard.cpp, src/settings_overlay.cpp …`: `SDL_GetError`
- `src/input_bindings.cpp, src/settings_overlay.cpp, src/wii_remote_input.cpp`: `SDL_GetGamepadAxis`
- `src/hle/input/pad.cpp, src/input_bindings.cpp, src/settings_overlay.cpp …`: `SDL_GetGamepadButton`
- `src/controller_mapping_wizard.cpp, src/motion_trick.cpp, src/settings_overlay.cpp …`: `SDL_GetGamepadFromID`
- `src/settings_overlay.cpp, src/wii_remote_input.cpp`: `SDL_GetGamepadFromPlayerIndex`
- `src/motion_trick.cpp, src/settings_overlay.cpp, src/wii_remote_input.cpp`: `SDL_GetGamepadID`
- `src/controller_mapping_wizard.cpp, src/settings_overlay.cpp, src/wii_remote_input.cpp`: `SDL_GetGamepadJoystick`
- `src/physical_wheel.cpp, src/settings_overlay.cpp, src/wii_remote_input.cpp`: `SDL_GetJoystickButton`
- `src/controller_mapping_wizard.cpp, src/physical_wheel.cpp, src/settings_overlay.cpp`: `SDL_GetJoysticks`
- `src/motion_trick.cpp, src/physical_wheel.cpp, src/settings_overlay.cpp …`: `SDL_GetKeyboardFocus`
- `src/settings_overlay.cpp, src/voice_chat.cpp`: `SDL_GetKeyboardState`
- `src/motion_trick.cpp`: `SDL_GetTicksNS`
- `src/platform/visionos/visionos_host.mm, src/settings_overlay.cpp`: `SDL_PushEvent`
- `src/controller_mapping_wizard.cpp, src/friend_code_keyboard.cpp, src/physical_wheel.cpp …`: `SDL_free`

