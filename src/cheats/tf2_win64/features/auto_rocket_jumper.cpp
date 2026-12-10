#include "../link.h"

CLASS_ALLOC(c_auto_rocket_jumper, auto_rocket_jumper);

// Full auto rocket jump. The sequence is:
//   1. plan  - figure out where the rocket has to land and the angle that gets it there,
//   2. fire  - snap onto that angle and press attack on the first tick of the sequence,
//   3. jump  - press jump on the tick the rocket reaches the ground, so the blast catches us
//              while we are leaving it.
// While airborne the planner looks up to ROCKET_JUMPER_MAX_AIR_TICKS ahead for its own landing,
// which is what lets the jump chain: the rocket is fired at the ground behind the landing spot and
// the blast pushes us forward while we are already falling.
void c_auto_rocket_jumper::run(){
  c_base_player* localplayer = utils::localplayer();
  if(localplayer == nullptr || !localplayer->is_valid() || !localplayer->is_alive()){
    reset();
    return;
  }

  if(!config->automation.auto_rocket_jumper){
    reset();
    return;
  }

  // Always require a key.
  if(!input_system->held(config->automation.auto_rocket_jumper_key)){
    reset();
    return;
  }

  c_base_weapon* weapon = localplayer->get_weapon();
  if(weapon == nullptr || !can_weapon_blast_jump()){
    reset();
    return;
  }

  if(localplayer->water_level() > 1 || (!weapon->is_rocket_launcher() && localplayer->water_level() > 0)){
    global->info_panel->add_entry(INFO_PANEL_AUTO_ROCKET_JUMPER, WXOR(L"IN DEEP WATER"), INFO_PANEL_WARNING_CLR);
    reset();
    null_fire_buttons();
    return;
  }

  const bool on_ground = (localplayer->entity_flags() & FL_ONGROUND) != 0;

  // There is a surface too close above us. Don't jump into it.
  if(!should_auto_jump()){
    global->info_panel->add_entry(INFO_PANEL_AUTO_ROCKET_JUMPER, WXOR(L"SURFACE ABOVE"), INFO_PANEL_WARNING_CLR);
    reset();
    null_fire_buttons();
    return;
  }

  // Fan jumps are hitscan, the projectile planner has nothing to simulate for them.
  if(!weapon->is_rocket_launcher()){
    fan_jump(localplayer, on_ground);
    return;
  }

  if(!is_performing_jump){
    if(!build_plan(jump_angles, hit_tick))
      return;

    is_performing_jump = true;
    frame              = 0;
    best_pitch         = jump_angles.x;
    best_yaw           = jump_angles.y;
    target_angle_time  = math::time() + utils::get_latency() + math::ticks_to_time(1);
  }

  // Double tap breaks the tick sequence, it would eat the command we fire in.
  global->allow_double_tap = false;

  frame++;

  global->info_panel->add_entry(INFO_PANEL_AUTO_ROCKET_JUMPER, WXOR(L"RUNNING"), INFO_PANEL_LEGIT_CLR);

  // First tick of the sequence: own the view and let the rocket go.
  if(frame == 1){
    global->current_cmd->view_angles = jump_angles;
    math::clamp_angles(global->current_cmd->view_angles);
    global->current_cmd->buttons |= IN_ATTACK;
  }

  // Jump on the tick the rocket reaches the ground. When the plan was made airborne this is the
  // first tick we are actually standing again, so the blast and the jump line up.
  if(frame >= hit_tick && on_ground){
    global->current_cmd->buttons |= (IN_JUMP | IN_DUCK);

    if(frame > hit_tick)
      reset();
  }

  if(frame > hit_tick + 8)
    reset();
}

bool c_auto_rocket_jumper::build_plan(vec3& out_angles, i32& out_hit_tick){
  c_base_player* localplayer = utils::localplayer();
  if(localplayer == nullptr || !localplayer->is_valid())
    return false;

  c_base_weapon* wep = localplayer->get_weapon();
  if(wep == nullptr || !wep->is_rocket_launcher())
    return false;

  // No point planning a jump we can't shoot.
  if(!localplayer->can_fire())
    return false;

  const bool on_ground = (localplayer->entity_flags() & FL_ONGROUND) != 0;
  const vec3 origin    = localplayer->origin();
  const vec3 shoot_pos = localplayer->shoot_pos();
  const vec3 wish      = get_wish_direction(localplayer, wep);

  // Everything below feeds the aimbot's own muzzle logic with our feet as the target.
  s_current_target_data ctx;
  memset(&ctx, 0, sizeof(ctx));

  ctx.localplayer      = localplayer;
  ctx.wep              = wep;
  ctx.entity           = localplayer;
  ctx.shoot_pos        = shoot_pos;
  ctx.aim_point        = origin;
  ctx.target_aim_point = origin;
  ctx.predicted_pos    = origin;
  ctx.predicted_obb    = localplayer->obb_center();
  ctx.proj_min         = vec3(0.f, 0.f, 0.f);
  // Aim at the point itself. get_correct_shoot_pos_info drops the aim by proj_max.z * 2 otherwise,
  // which on our own bounding box would put the target 164 units under the floor.
  ctx.proj_max         = vec3(0.f, 0.f, 0.f);

  if(!projectile_aimbot->get_correct_shoot_pos_info(&ctx, true))
    return false;

  // How far the muzzle sits from our eyes tells us how far ahead of the feet the rocket would land.
  // AIM_RocketJump uses the same heuristic, it stays sane for every launcher and rocket speed.
  const vec3 muzzle_offset = (ctx.proj_shoot_pos - shoot_pos);
  float      aim_offset    = math::sqrt((2.f * muzzle_offset.y * muzzle_offset.y) + (muzzle_offset.z * muzzle_offset.z));
  aim_offset               = math::clamp(aim_offset, 24.f, 128.f);

  vec3 point;
  vec3 landing_pos;
  bool air_landing = false;

  if(on_ground){
    // Rocket lands behind us, the blast pushes us forward.
    point = origin - (wish * aim_offset);
  }
  else{
    // Airborne: find where we touch the ground and put the rocket behind that spot.
    s_entity_predict_ctx predict(localplayer, 0);
    if(predict.predicted_entity == nullptr || predict.prediction_broken)
      return false;

    predict.predicted_origin   = origin;
    predict.predicted_velocity = localplayer->velocity();
    predict.flags              = 0;

    bool found = false;
    for(i32 i = 1; i <= ROCKET_JUMPER_MAX_AIR_TICKS; i++){
      if(!entity_prediction->predict_tick(&predict))
        break;

      if(!(predict.predicted_flags & FL_ONGROUND))
        continue;

      vec3 landing_dir = predict.predicted_velocity;
      landing_dir.z    = 0.f;

      const float speed = landing_dir.length();
      landing_dir       = speed > 25.f ? (landing_dir / speed) : wish;

      landing_pos  = predict.predicted_origin;
      air_landing  = true;
      point        = landing_pos - (landing_dir * aim_offset);
      found        = true;
      break;
    }

    // Still flying up, there is nothing to boost off yet.
    if(!found)
      return false;
  }

  // Solve the angle for a given aim point. calc_gravity_offset moves target_aim_point, so both it
  // and aim_point are reset on every call.
  auto solve_angle = [&](vec3 target, vec3& angles, float& travel_time)->bool{
    ctx.aim_point        = target;
    ctx.target_aim_point = target;

    if(!projectile_aimbot->get_correct_shoot_pos_info(&ctx, true))
      return false;

    ctx.proj_speed   = wep->get_projectile_speed(ctx.aim_angle);
    ctx.proj_gravity = wep->get_projectile_gravity();

    if(!projectile_aimbot->calc_travel_time(ctx.proj_shoot_pos, ctx.target_aim_point, ctx.proj_speed, travel_time))
      return false;

    // Rockets follow the ballistic arc too. The aimbot already knows how to pull the aim point up
    // for it, so reuse that instead of re-deriving the drop per weapon.
    if(ctx.proj_gravity > 0.f){
      float gravity_travel_time = travel_time;
      if(projectile_aimbot->calc_gravity_offset(&ctx, &gravity_travel_time)){
        travel_time   = gravity_travel_time;
        ctx.aim_angle = math::calc_view_angle(ctx.proj_shoot_pos, ctx.target_aim_point);
      }
    }

    angles = math::clamp_angles(ctx.aim_angle);
    return true;
  };

  vec3  angles;
  float travel_time = 0.f;
  if(!solve_angle(point, angles, travel_time))
    return false;

  // The muzzle offset only approximates where the rocket comes down. Measure the real impact in
  // lockstep with our own movement and shift the aim point by the horizontal error, once.
  i32  hit_ticks = 0;
  vec3 blast(0.f, 0.f, 0.f);
  if(!measure_blast(wep, angles, hit_ticks, blast))
    return false;

  // The blast belongs behind us along the wish/landing direction, so the miss is measured against the
  // intended blast spot (point), not against our feet. Measuring against the feet would pull the shot
  // to a straight-down rocket and kill the forward push.
  const vec3 reference = point;

  vec3 error = blast - reference;
  error.z    = 0.f;

  if(error.length() > 8.f){
    vec3  corrected        = point - (error * 0.8f);
    vec3  corrected_angles;
    float corrected_time   = 0.f;
    i32   corrected_ticks  = 0;
    vec3  corrected_blast(0.f, 0.f, 0.f);

    if(solve_angle(corrected, corrected_angles, corrected_time) &&
       measure_blast(wep, corrected_angles, corrected_ticks, corrected_blast)){
      vec3 corrected_error = corrected_blast - reference;
      corrected_error.z    = 0.f;

      if(corrected_error.length() < error.length()){
        point       = corrected;
        angles      = corrected_angles;
        travel_time = corrected_time;
        hit_ticks   = corrected_ticks;
        blast       = corrected_blast;
        error       = corrected_error;
      }
    }
  }

  // Last gate. The rocket has to land where we aimed it; a wall, a ledge or a bad arc otherwise
  // gives us a rocket that detonates somewhere useless. When we are airborne it also has to reach
  // the ground our landing was predicted on, not some ledge at our own height.
  if((blast - point).length() > ROCKET_JUMPER_MAX_MISS_DIST)
    return false;

  if(air_landing && math::abs(blast.z - landing_pos.z) > 48.f)
    return false;

  jump_point   = point;
  out_angles   = angles;
  out_hit_tick = math::biggest(hit_ticks, 1);

  return true;
}

vec3 c_auto_rocket_jumper::get_wish_direction(c_base_player* localplayer, c_base_weapon* wep){
  c_user_cmd* cmd = global->current_cmd;

  float fmove = cmd->move.x;
  float smove = cmd->move.y;

  // Movement features (auto stop, auto peek) zero the scaled values, so fall back to the buttons
  // the player is actually holding.
  if(math::abs(fmove) < 0.1f && math::abs(smove) < 0.1f){
    if(global->original_cmd.buttons & IN_FORWARD)
      fmove = 450.f;
    else if(global->original_cmd.buttons & IN_BACK)
      fmove = -450.f;

    if(global->original_cmd.buttons & IN_MOVERIGHT || global->original_cmd.buttons & IN_RIGHT)
      smove = 450.f;
    else if(global->original_cmd.buttons & IN_MOVELEFT || global->original_cmd.buttons & IN_LEFT)
      smove = -450.f;
  }

  vec3 fwd, right;
  math::angle_2_vector(vec3(0.f, cmd->view_angles.y, 0.f), &fwd, &right, nullptr);

  vec3 wish = (fwd * fmove) + (right * smove);
  wish.z    = 0.f;

  if(wish.length_sqr() < 1.f){
    // Standing still: push the rocket behind the view direction so we get thrown forward.
    wish   = fwd;
    wish.z = 0.f;
  }

  wish.normalize();
  return wish;
}

bool c_auto_rocket_jumper::measure_blast(c_base_weapon* wep, vec3 angles, i32& out_ticks, vec3& out_blast){
  c_base_player* localplayer = utils::localplayer();
  if(localplayer == nullptr || !localplayer->is_valid())
    return false;

  // Our own movement runs next to the rocket so the impact tick and the position we will occupy at
  // that tick are measured together, not estimated from the travel time.
  s_entity_predict_ctx predict(localplayer, 0);
  if(predict.predicted_entity == nullptr || predict.prediction_broken)
    return false;

  predict.predicted_origin   = localplayer->origin();
  predict.predicted_velocity = localplayer->velocity();
  predict.flags              = 0;

  s_projectile_simulation_context sim(wep, angles, true, false, false, false);
  if(!sim.valid)
    return false;

  sim.single_step();

  const i32 max_ticks = math::time_to_ticks(0.6f);
  for(i32 i = 1; i <= max_ticks; i++){
    const bool rocket_alive = proj_simulate->predict_tick(&sim);

    // Collisions are a normal outcome for predict_tick, so the movement prediction result is not
    // checked: it only needs to advance one tick.
    entity_prediction->predict_tick(&predict);

    if(sim.tr.started_solid)
      return false;

    if(sim.tr.fraction < 1.f){
      out_ticks = i;
      out_blast = sim.tr.end;
      return true;
    }

    if(!rocket_alive)
      return false;
  }

  return false;
}

bool c_auto_rocket_jumper::simulate_blast(c_base_weapon* wep, vec3 angles, vec3 point){
  s_projectile_simulation_context sim(wep, angles, true, false, false, false);
  if(!sim.valid)
    return false;

  sim.single_step();

  for(i32 i = 0; i < math::time_to_ticks(0.6f); i++){
    const bool alive = proj_simulate->predict_tick(&sim);

    if(sim.tr.started_solid)
      return false;

    // predict_tick stops on the first collision tick and leaves the trace filled in.
    if(sim.tr.fraction < 1.f)
      return (sim.tr.end - point).length() <= ROCKET_JUMPER_MAX_MISS_DIST;

    if(!alive)
      return false;
  }

  return false;
}

void c_auto_rocket_jumper::fan_jump(c_base_player* localplayer, bool on_ground){
  is_performing_jump = false;

  if(on_ground){
    global->info_panel->add_entry(INFO_PANEL_AUTO_ROCKET_JUMPER, WXOR(L"NOT IN AIR"), INFO_PANEL_WARNING_CLR);
    null_fire_buttons();
    return;
  }

  if(!localplayer->can_fire()){
    null_fire_buttons();
    return;
  }

  best_pitch = 89.f;
  best_yaw   = global->current_cmd->view_angles.y;

  is_performing_jump = true;
  frame              = 1;
  hit_tick           = 1;

  global->current_cmd->view_angles = vec3(best_pitch, best_yaw, 0.f);
  global->current_cmd->buttons    |= IN_ATTACK;
}

bool c_auto_rocket_jumper::should_target_angle(float& pitch, float& yaw, i32 scan){
  c_base_player* localplayer = utils::localplayer();
  if(localplayer == nullptr)
    return false;

  if(!localplayer->is_valid())
    return false;

  vec3 start_pos = localplayer->origin();
  vec3 mins      = localplayer->obb_mins();
  vec3 maxs      = localplayer->obb_maxs();
  vec3 pos       = create_trace_point(start_pos, pitch, yaw, ROCKET_JUMPER_TRACE_SIZE);
  s_trace trace  = global->trace->ray_obb(start_pos, pos, mins, maxs, mask_playersolid);
  if(trace.hit_entity != nullptr)
    return true;

  bool  found_target   = false;
  float best_fraction  = 1.0f;

  //Pitch scan.
  if(scan == 0){
    for(float x = 65.f; x <= 87.f; x += 1.0f){
      vec3 pos      = create_trace_point(start_pos, x, yaw, ROCKET_JUMPER_TRACE_SIZE);
      s_trace trace = global->trace->ray_obb(start_pos, pos, mins, maxs, mask_playersolid);

      // Must hit a surface that is close to us.
      if(trace.fraction >= best_fraction || trace.fraction >= 1.0f || trace.hit_entity == nullptr)
        continue;

      pitch         = x;
      best_fraction = trace.fraction;
      found_target  = true;
    }
  }
  else if(scan == 1){
    for(float y = yaw - 90.f; y <= yaw + 90.f; y += 10.0f){
      vec3 pos      = create_trace_point(start_pos, pitch, y, ROCKET_JUMPER_TRACE_SIZE);
      s_trace trace = global->trace->ray_obb(start_pos, pos, mins, maxs, mask_playersolid);

      if(trace.fraction >= best_fraction || trace.fraction >= 1.0f || trace.hit_entity == nullptr)
        continue;

      yaw           = y;
      best_fraction = trace.fraction;
      found_target  = true;
    }
  }
  else if(scan == 2){
    for(float x = 65.f; x <= 87.f; x += 1.0f){
      for(float y = yaw - 90.f; y <= yaw + 90.f; y += 10.0f){
        vec3 pos      = create_trace_point(start_pos, x, y, ROCKET_JUMPER_TRACE_SIZE);
        s_trace trace = global->trace->ray_obb(start_pos, pos, mins, maxs, mask_playersolid);

        if(trace.fraction >= best_fraction || trace.fraction >= 1.0f || trace.hit_entity == nullptr)
          continue;

        pitch         = x;
        yaw           = y;
        best_fraction = trace.fraction;
        found_target  = true;
      }
    }
  }

  return found_target && best_fraction != 1.0f;
}

bool c_auto_rocket_jumper::can_weapon_blast_jump(){
  c_base_player* localplayer = utils::localplayer();
  if(localplayer == nullptr)
    return false;

  if(!localplayer->is_valid())
    return false;

  c_base_weapon* wep = localplayer->get_weapon();
  if(wep == nullptr)
    return false;

  if(wep->is_rocket_launcher() || wep->weapon_id() == WPN_Detonator || wep->weapon_id() == WPN_ScorchShot || wep->weapon_id() == WPN_FAN || wep->weapon_id() == WPN_FestiveFAN)
    return true;

  return false;
}

bool c_auto_rocket_jumper::should_auto_jump(){
  c_base_player* localplayer = utils::localplayer();
  if(localplayer == nullptr)
    return false;

  if(!localplayer->is_valid())
    return false;

  if(!(localplayer->entity_flags() & FL_ONGROUND))
    return true;

  float ping = math::clamp(utils::get_latency(), 0.1f, 4.f);

  vec3 mins      = localplayer->obb_mins();
  vec3 maxs      = localplayer->obb_maxs();
  vec3 shoot_pos = utils::trace_line(localplayer->shoot_pos(), localplayer->shoot_pos() + (localplayer->velocity() * ping));

  vec3 pos      = create_trace_point(shoot_pos, -89.f, global->current_cmd->view_angles.y, ROCKET_JUMPER_OBSTRUCTION_ABOVE_SIZE);
  s_trace trace = global->trace->ray_obb(shoot_pos, pos, mins, maxs, mask_playersolid);

  return trace.hit_entity == nullptr;
}
