"""Independent schema-2 oracle and legacy column correspondence."""
# SPDX-License-Identifier: GPL-3.0-or-later
import subprocess
import sys


CORE = """schema,row_index,row_count,game
game_version,game_commit,game_dirty,agonvec_version,agonvec_commit,agonvec_dirty,runtime_version,runtime_commit,runtime_dirty,ez80math_version,ez80math_commit,ez80math_dirty
agondev_version,compiler_version,build_profile,optimization,build_flags,build_id,binary_bytes
platform,emulator,emulator_version,host_os,host_arch,mos_version,vdp_version,hardware_id,run_utc,platform_origin,emulator_origin,host_os_origin,host_arch_origin
profile,reference,run_status,run_reason,status,reason
seed_req,seed,seed_mode,steps_req,step_budget,steps,aspect_req,aspect_config,aspect_origin,aspect_render
sound_req,sound,auto_req,auto,diag_req,diag,highscore_req,highscore,renderer,ack
frames,frame_basis,ticks,tick_hz,fps,fps_min,fps_max,fps_rule,window_rule,window_ticks,window_count
total_sum,total_avg,total_max,geometry_sum,geometry_avg,geometry_max,audio_sum,audio_avg,audio_max
init_ticks,renderer_init_ticks,renderer_upload_bytes,sound_init_ticks,sound_upload_bytes,end_hash_kind,end_hash"""
AO = """ao_selection,ao_kernel,ao_mode,ao_start_wave_req,ao_start_wave,ao_lives_req,ao_lives,ao_auto_timing_req,ao_auto_timing,ao_ufo_req,ao_ufo,ao_damping_req,ao_damping,ao_hyperspace_req,ao_hyperspace
ao_step_ticks,ao_catchup_max,ao_game_overs,ao_controller,ao_short_run
ao_dt0,ao_dt1,ao_dt2,ao_dt3,ao_dt4,ao_dt5,ao_dt6,ao_dt7,ao_dt8,ao_dt9,ao_dt10,ao_dt11,ao_dt12,ao_dt13,ao_dt14,ao_dt15,ao_dt16plus"""
AZ = """az_build,az_profile,az_scene,az_variant,az_order,az_leg,az_radius,az_fade,az_starts,az_sound_mode
az_demo_sound_req,az_demo_sound,az_statistics_req,az_statistics,az_report_req,az_report,az_input,az_renderer_req,az_ack_req,az_warmup_ticks,az_warmup_frames,az_target_ticks,az_target_frames,az_steps_per_frame
az_lt15,az_lt20,az_lt25,az_ge25,az_longest_ticks,az_slow_run,az_gp_errors
az_sim_ticks,az_input_ticks,az_geom_ticks,az_geom_tx_ticks,az_hud_ticks,az_hud_tx_ticks,az_fence_ticks,az_admin_ticks,az_report_ticks,az_loop_ticks,az_wait_ticks,az_ready,az_blocked,az_audio_tx_ticks
az_logical_sum,az_logical_avg,az_logical_max,az_reduction_pct,az_objects,az_vertices,az_lines,az_direct,az_resident,az_fallback,az_model_bytes,az_model_vertices,az_model_lines,az_model_peak,az_bg_bytes,az_bg_logical
az_world_init_ticks,az_cells,az_base_ticks,az_axis_ticks,az_diag_ticks,az_life_ticks,az_base_max,az_axis_max,az_diag_max,az_life_max
az_geometry_hash,az_state_hash,az_motion_hash,az_input_hash,az_signature_set
az_tank_direct,az_tank_resident,az_missile_direct,az_missile_resident,az_saucer_direct,az_saucer_resident"""
OLD = ("schema,game,version,build,profile,scene,variant,order,leg,seed,seed_mode,aspect,renderer,ack,sound,diag,"
       "radius,fade,auto,starts,frames,steps,ticks,fps,fps_min,fps_max,lt15,lt20,lt25,ge25,longest_ticks,"
       "slow_run,gp_errors,sim_ticks,input_ticks,geom_ticks,geom_tx_ticks,hud_ticks,hud_tx_ticks,fence_ticks,"
       "admin_ticks,report_ticks,loop_ticks,wait_ticks,ready,blocked,audio_tx_ticks,total_sum,total_avg,total_max,"
       "geometry_sum,geometry_avg,geometry_max,audio_sum,audio_avg,audio_max,logical_sum,logical_avg,logical_max,"
       "reduction_pct,objects,vertices,lines,direct,resident,fallback,model_bytes,model_vertices,model_lines,"
       "model_peak,bg_bytes,bg_logical,init_ticks,renderer_init_ticks,renderer_upload_bytes,sound_init_ticks,"
       "sound_upload_bytes,world_init_ticks,cells,base_ticks,axis_ticks,diag_ticks,life_ticks,base_max,axis_max,"
       "diag_max,life_max,geometry_hash,state_hash,motion_hash,gameplay_hash,input_hash,status,reason,tank_direct,"
       "tank_resident,missile_direct,missile_resident,saucer_direct,saucer_resident,sound_mode").split(",")


def columns(ao):
    header = (CORE + "\n" + (AO if ao else AZ)).replace("\n", ",")
    keys = header.split(",")
    assert len(header) + 1 == (1407 if ao else 2125)
    assert len(keys) == len(set(keys)) == (126 if ao else 171)
    assert keys[88] == "end_hash"
    return keys


def mapping():
    special = {"version": "game_version", "aspect": "aspect_render", "gameplay_hash": "end_hash"}
    extension = {4, 5, 6, 7, 8, 9, 17, 18, 20, 92, *range(27, 48), *range(57, 73),
                 *range(78, 91), *range(95, 102)}
    fields = [("az_" + name if i in extension else special.get(name, name))
              for i, name in enumerate(OLD, 1)]
    assert len(set(OLD)) == len(set(fields)) == 101 and set(fields) <= set(columns(False))
    assert set(columns(False)[89:]) - set(fields) == {
        "az_demo_sound_req", "az_demo_sound", "az_statistics_req", "az_statistics", "az_report_req",
        "az_report", "az_input", "az_renderer_req", "az_ack_req", "az_warmup_ticks", "az_warmup_frames",
        "az_target_ticks", "az_target_frames", "az_steps_per_frame", "az_signature_set"}
    return dict(zip(OLD, fields))


def golden(ao, mode="", metadata=None):
    names = columns(ao)
    lines = [",".join(names)]
    count = 1 if ao or mode == "e" else 2
    for i in range(1, count+1):
        row = dict(schema=2, row_index=i, row_count=count, game="AGONOIDS" if ao else "AGONZONE",
                   game_version="0.2.1" if ao else "0.2.0", agonvec_version="0.1.11",
                   build_profile="development", profile="w10" if ao else "motor", reference="REFERENCE",
                   run_status="OK", status="OK", aspect_config="4:3", aspect_origin="DEFAULT:SKIPPED")
        for field in ("platform", "emulator", "host_os", "host_arch"):
            row[field+"_origin"] = "DEFAULT:MISSING"
        row.update(metadata or {})
        if mode != "e":
            row.update(aspect_render="4:3", diag="OFF", highscore="OFF", tick_hz=120)
        if ao:
            row.update(seed=4242, seed_mode="FIXED", step_budget=3600, steps=3600, sound="OFF", auto="FULL",
                       renderer="AO_VECTOR", ack="NONE", frames=1800, frame_basis="submitted", ticks=7201,
                       fps="29.9", fps_min="29.7", fps_max="30.0", fps_rule="floor10", window_rule="elapsed_ge",
                       window_ticks=120, window_count=60, end_hash_kind="ao_fnv1a32_le913_v1", end_hash=0x1B78125C,
                       ao_selection="named", ao_kernel="ADL", ao_mode=129, ao_start_wave=10, ao_lives=3,
                       ao_auto_timing="FAST", ao_ufo="ON", ao_damping="ON", ao_hyperspace="ON", ao_step_ticks=2,
                       ao_catchup_max=8, ao_game_overs=0, ao_controller="COMPLETE", ao_short_run=0)
            row.update(dict.fromkeys(names[-17:], 0))
            row.update(ao_dt4=1799, ao_dt5=1)
        else:
            row.update(az_build="0.2.0-signed12", az_profile="sound", az_scene="SOUND",
                       az_variant="OFF" if i == 1 else "MOTOR", az_order="forward", az_leg=i)
            if mode == "e":
                row.update(run_status="ERR", run_reason="SETUP", status="ERR", reason="SETUP")
            else:
                row.update(step_budget=1024, steps=1024, sound="OFF" if i == 1 else "ON", auto="OFF",
                           renderer="FULL-P", ack="D", frames=256, frame_basis="confirmed", ticks=1000,
                           fps="30.7", fps_rule="nearest10", total_sum=30080, total_avg=118, geometry_sum=28800,
                           geometry_avg=113, audio_sum=0, audio_avg=0, az_demo_sound="OFF", az_statistics="ON",
                           az_report="OFF", az_input="FIXTURE", az_warmup_frames=8, az_target_frames=256,
                           az_steps_per_frame=4, az_gp_errors=0, az_sim_ticks=80, az_input_ticks=100,
                           az_geom_ticks=200, az_geom_tx_ticks=300, az_hud_ticks=70, az_hud_tx_ticks=50,
                           az_fence_ticks=180, az_admin_ticks=40, az_report_ticks=20, az_loop_ticks=40,
                           az_wait_ticks=11, az_ready=250, az_blocked=6, az_audio_tx_ticks=0,
                           az_logical_sum=25600, az_logical_avg=100, az_reduction_pct="-12.5",
                           az_objects=512, az_vertices=4096, az_lines=2048, az_direct=256, az_resident=256,
                           az_fallback=0, az_state_hash=2**32-1, az_signature_set="az_suite_v1")
                if i == 1:
                    row.update(renderer_init_ticks=6, renderer_upload_bytes=512, sound_init_ticks=3,
                               sound_upload_bytes=17)
                else:
                    row.update(az_sound_mode="PCM" if mode == "m" else "SYNTH")
                if mode == "a":
                    row.update(run_status="ABORTED", run_reason="USER")
                    if i == 2:
                        row.update(status="ABORTED", reason="USER")
                if mode == "r":
                    row.update(run_status="ERR", run_reason="RESULT_TEXT")
                if mode == "m":
                    row.update(seed="MIXED", seed_mode="VARIABLE")
                if mode == "z":
                    row.update(seed=0, seed_mode="FIXTURE", frames=0, ticks=0, fps="",
                               total_avg="", geometry_avg="", audio_avg="")
        assert row.keys() <= set(names)
        lines.append(",".join(str(row.get(name, "")) for name in names))
    return ("\n".join(lines) + "\n").encode()


if __name__ == "__main__":
    ao, az = sys.argv[1:]
    assert subprocess.check_output([ao]) == golden(True)
    for mode in ("", "a", "e", "r", "m", "z"):
        assert subprocess.check_output([az, mode]) == golden(False, mode), mode
    for mode in ("f", "i", "h"):
        lines = golden(False).splitlines(keepends=True)
        assert subprocess.check_output([az, mode]) == b"".join(lines[:1 if mode == "h" else 2])
    print(f"benchmark_csv: golden 126/171, legacy {len(mapping())}/101 OK")
