#pragma once

#define ROCKET_JUMPER_TRACE_SIZE 96.f
#define ROCKET_JUMPER_OBSTRUCTION_ABOVE_SIZE 272.f

// How many ticks ahead the jumper looks for its own landing while airborne.
// Anything further out means we are still flying up and a rocket would be wasted.
#define ROCKET_JUMPER_MAX_AIR_TICKS 10

// A blast that lands further than this from the intended point is a wasted rocket, don't fire.
#define ROCKET_JUMPER_MAX_MISS_DIST 128.f

class c_auto_rocket_jumper{
public:

  void run();
  bool should_target_angle(float& pitch, float& yaw, i32 scan = -1);

  ALWAYSINLINE void null_fire_buttons(){
    global->current_cmd->buttons &= ~IN_ATTACK;
    global->current_cmd->buttons &= ~IN_ATTACK2;
  }

  bool can_weapon_blast_jump();

  bool should_auto_jump();

  ALWAYSINLINE vec3 create_trace_point(vec3 trace_pos, float pitch, float yaw, float length){
    vec3 fwd;
    math::angle_2_vector(vec3(pitch, yaw, 0.f), &fwd, nullptr, nullptr);
    return (fwd * length) + trace_pos;
  }

  // Builds the whole jump: the angle to fire at and the tick the rocket reaches the ground.
  bool build_plan(vec3& out_angles, i32& out_hit_tick);

  // Horizontal direction the player wants to move in, or the view direction when standing still.
  vec3 get_wish_direction(c_base_player* localplayer, c_base_weapon* wep);

  // Confirms the rocket actually reaches the intended point instead of a wall or a ledge.
  bool simulate_blast(c_base_weapon* wep, vec3 angles, vec3 point);

  // Runs the rocket and our own movement in lockstep and reports the impact tick and position.
  bool measure_blast(c_base_weapon* wep, vec3 angles, i32& out_ticks, vec3& out_blast);

  // Fan jumps are hitscan, they keep the old "aim straight down while airborne" behaviour.
  void fan_jump(c_base_player* localplayer, bool on_ground);

  ALWAYSINLINE void reset(){
    is_performing_jump = false;
    frame              = 0;
    hit_tick           = 0;
    jump_angles        = vec3(0.f, 0.f, 0.f);
    jump_point         = vec3(0.f, 0.f, 0.f);
  }

  float target_angle_time   = 0.f;
  float best_pitch          = 0.f;
  float best_yaw            = 0.f;

  bool  is_performing_jump  = false;

  // Tick sequence state. frame counts create_move calls since the plan was made.
  i32   frame               = 0;
  i32   hit_tick            = 0;
  vec3  jump_angles         = vec3(0.f, 0.f, 0.f);
  vec3  jump_point          = vec3(0.f, 0.f, 0.f);
};

CLASS_EXTERN(c_auto_rocket_jumper, auto_rocket_jumper);
