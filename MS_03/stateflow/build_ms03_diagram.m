function build_ms03_diagram(runValidation)
%BUILD_MS03_DIAGRAM  Generate MS_03/MS_03_Team_49_Diagram.slx (Team 49, Member 3).
%
%   build_ms03_diagram          build the model, then run validate_ms03_diagram
%   build_ms03_diagram(false)   build the model only
%
%   Rebuilds the MS_02 "LogicGridCar" chart (same five Moore-style parallel
%   regions: GameFlow, OrbAuth, Vision, CarDrive, Reward) and completes it for
%   MS_03 (MS_03 Description section 1.c):
%     - every function has real logic, named after MS_03_Team_49_Code/drivers
%       (car_drive, rgb_led_set_color, servo_set_angle, ...) and after the
%       state-machine logic (validate_code, plan_move, vision_check, ...);
%     - constants mirror app/config.h and app/sm_types.h;
%     - the logic is scheduled like the FreeRTOS design: one region per task,
%       region execution order = task priority, Stateflow messages = queues,
%       after(...) = software timers, every(n, tick) / a tick counter = task periods.
%
%   The model contains its own test scenario (model InitFcn), so pressing Run
%   in Simulink plays a full game: wrong code, unlock, orb warning, moves,
%   desync, marker lost, win, reset.
%
%   Running this script OVERWRITES MS_03_Team_49_Diagram.slx. Make changes
%   here and rebuild instead of hand-editing the .slx.

if nargin < 1
    runValidation = true;
end

% ---------------------------------------------------------------------------
% Open team question (context.md section 8): what do LEFT / RIGHT do?
%   0 = pivot 90 deg in place (current default)
%   1 = pivot 90 deg, then drive one cell forward
% Change this one value and rebuild if the team decides otherwise.
LEFT_RIGHT_MOVES_FORWARD = 0;
% ---------------------------------------------------------------------------

here    = fileparts(mfilename('fullpath'));
outDir  = fileparts(here);                 % MS_03/
mdl     = 'MS_03_Team_49_Diagram';
outFile = fullfile(outDir, [mdl '.slx']);

% Build and validate in a local temp folder, then publish the finished file.
% (MATLAB Drive is cloud-synced: re-opening a file right after saving it there
% can fail with "Could not open source package" while the sync is in progress.)
workDir = fullfile(tempdir, 'ms03_build');
if ~isfolder(workDir)
    mkdir(workDir);
end
workFile = fullfile(workDir, [mdl '.slx']);

% Keep Simulink's generated cache in the temp folder too, otherwise it tries
% to write an .slxc next to the scripts on MATLAB Drive and warns.
try
    Simulink.fileGenControl('set', 'CacheFolder', workDir, 'CodeGenFolder', workDir);
catch
end

if bdIsLoaded(mdl)
    close_system(mdl, 0);
end
if isfile(workFile)
    delete(workFile);
end

fprintf('Building %s ...\n', outFile);
new_system(mdl);
chartPath = [mdl '/LogicGridCar'];
add_block('sflib/Chart', chartPath, 'Position', [300 30 560 620]);

bd = find(sfroot, '-isa', 'Simulink.BlockDiagram', 'Name', mdl);
ch = bd.find('-isa', 'Stateflow.Chart');

ch.ActionLanguage = 'C';
ch.ChartUpdate    = 'DISCRETE';
ch.SampleTime     = '0.01';        % 10 ms = motor_task tick (FreeRTOS 1 kHz tick)
ch.Decomposition  = 'PARALLEL_AND';
% (Per-transition ExecutionOrder values set below are honored directly by
% this Stateflow release; no separate chart-level toggle is needed/exists.)

addChartData(ch, LEFT_RIGHT_MOVES_FORWARD);
addMessages(ch);

buildCarDrive(ch);    % execution order 1 = motor_task      (prio 6)
buildOrbAuth(ch);     % execution order 2 = sensor_task     (prio 5)
buildVision(ch);      % execution order 3 = comm_task       (prio 4)
buildGameFlow(ch);    % execution order 4 = supervisor_task (prio 3)
buildReward(ch);      % execution order 5 = feedback_task   (prio 2)
buildDisplay(ch);     % execution order 6 = display_task    (prio 1)

addFunctions(ch);
addNotes(ch);

buildHarness(mdl);

nStates = numel(ch.find('-isa', 'Stateflow.State'));
nTrans  = numel(ch.find('-isa', 'Stateflow.Transition'));
nFcns   = numel(ch.find('-isa', 'Stateflow.EMFunction'));
nMsgs   = numel(ch.find('-isa', 'Stateflow.Message'));
fprintf('Chart: %d states, %d transitions, %d functions, %d messages.\n', ...
    nStates, nTrans, nFcns, nMsgs);

compiled = true;
try
    set_param(mdl, 'SimulationCommand', 'update');
    fprintf('Diagram update (compile) OK.\n');
catch err
    compiled = false;
    fprintf(2, '\nDiagram update FAILED. Send this report back:\n%s\n', getReport(err, 'extended'));
    printCauses(err, 1);
    % Stateflow reports the offending object only in its own parse log.
    try
        bad = ch.find('-isa', 'Stateflow.State', '-or', '-isa', 'Stateflow.Transition');
        for k = 1:numel(bad)
            msg = '';
            try
                msg = bad(k).Debug.Parse.Message;   % empty when the object parsed cleanly
            catch
            end
            if ~isempty(msg)
                fprintf(2, '  parse error on %s "%s": %s\n', class(bad(k)), ...
                    strtrim(strtok(bad(k).LabelString, newline)), msg);
            end
        end
    catch
    end
end

save_system(mdl, workFile);
close_system(mdl, 0);
fprintf('Saved local build %s\n', workFile);

if runValidation && compiled
    try
        validate_ms03_diagram(workFile);
    catch err
        fprintf(2, '\nValidation could not complete. Send this report back:\n%s\n', getReport(err, 'extended'));
    end
end

if compiled
    publishModel(workFile, outFile);
end
end

function printCauses(err, depth)
for k = 1:numel(err.cause)
    fprintf(2, '%scause %d: %s\n', repmat('  ', 1, depth), k, err.cause{k}.message);
    printCauses(err.cause{k}, depth + 1);
end
end

function publishModel(src, dst)
% Copy the finished model into the MS_03 folder and check the copy is a valid
% package (an .slx is a zip archive). Retries while a cloud drive syncs.
copyfile(src, dst, 'f');
ok = false;
nBytes = 0;
for attempt = 1:5
    d = dir(dst);
    if ~isempty(d)
        nBytes = d(1).bytes;
    end
    if nBytes > 0
        probe = tempname;
        mkdir(probe);
        try
            ok = ~isempty(unzip(dst, probe));
        catch
            ok = false;
        end
        rmdir(probe, 's');
    end
    if ok
        break;
    end
    pause(2);
end
if ok
    fprintf('Published %s (%d bytes) - package check OK.\n', dst, nBytes);
else
    fprintf(2, ['Published %s but the package check failed (%d bytes).\n' ...
        'A good copy is at %s - download that one instead.\n'], dst, nBytes, src);
end
end

% ===========================================================================
% Chart data: inputs, outputs, locals, constants
% ===========================================================================
function addChartData(ch, leftRightMovesForward)
% Inputs (port order). Names match the MS_02 legend where they existed.
inputs = {
    'cmd_key',  'double'    % KEY <code> from the web keypad (0 = no submission)
    'cmd_move', 'double'    % MOVE U/D/L/R = 1/2/3/4 (move_dir_t), 0 = none
    'h',        'boolean'   % hand on capacitive orb (debounced, sensor_task)
    'l',        'boolean'   % maze-end limit switch
    'r',        'boolean'   % reset (button or web RESET)
    'v',        'boolean'   % ArUco marker visible (laptop vision)
    'cam_row',  'double'    % CELL <row> <col> from the laptop
    'cam_col',  'double'
    };
for k = 1:size(inputs, 1)
    addData(ch, inputs{k,1}, 'Input', inputs{k,2}, '');
end

% Outputs (port order). Each output has exactly ONE owner region.
outputs = {
    'ui'           % GameFlow: game_state_t (0 KEYPAD_LOCKED .. 7 WON)
    'ui_msg'       % GameFlow: web/LCD message code (see note box)
    'sync'         % Vision:   1 SYNCED, 2 DESYNC, 3 NOT VISIBLE (MS_02 legend)
    'rgb'          % OrbAuth:  rgb_color_t (1 red, 2 green, 3 blue)
    'buzzer'       % OrbAuth
    'motor_cmd'    % CarDrive: motor_cmd_type_t
    'motor_l'      % CarDrive: car_drive() left speed  (-255..255)
    'motor_r'      % CarDrive: car_drive() right speed (-255..255)
    'magnet'       % Reward:   1 = electromagnet holds, 0 = released
    'servo'        % Reward:   servo angle (deg)
    'pos_row'      % GameFlow: virtual car position / heading
    'pos_col'
    'pos_heading'  % 0 N, 1 E, 2 S, 3 W (car_heading_t)
    'lcd_msg'      % Display:  message currently shown on the 16x2 LCD
    'lcd_ticks'    % Display:  ticks since the last refresh (exposed for debugging)
    };
for k = 1:numel(outputs)
    addData(ch, outputs{k}, 'Output', 'double', '0');
end

locals = {
    'tgt_row',     'double',  '0'   % pose the car will have if the step succeeds
    'tgt_col',     'double',  '0'
    'tgt_heading', 'double',  '0'
    'req_cmd',     'double',  '0'   % motor command requested by plan_move
    'move_ok',     'boolean', '0'
    'mcmd',        'double',  '0'   % motor command being executed (CarDrive)
    'mdur',        'double',  '0'   % its duration in ms
    'exp_cell',    'double',  '0'   % cell index the supervisor expects (Vision)
    'vstat',       'double',  '0'   % last vision verdict (vision_status_t)
    };
for k = 1:size(locals, 1)
    addData(ch, locals{k,1}, 'Local', locals{k,2}, locals{k,3});
end

consts = {
    % app/config.h (commit 570e8aa: 3x2 maze, 330 mm cells)
    'CLUE_CODE',                4915
    'MAZE_ROWS',                3
    'MAZE_COLS',                2
    'START_ROW',                2
    'START_COL',                1
    'START_HEADING',            0
    'END_ROW',                  0
    'END_COL',                  0
    'STEP_FORWARD_MS',          900
    'STEP_BACKWARD_MS',         900
    'PIVOT_LEFT_90_DEG_MS',     1600    % left pivot is slower (weaker right motor)
    'PIVOT_RIGHT_90_DEG_MS',    850
    'DRIVE_SPEED_PWM',          255     % nominal drive speed, scaled by the per-wheel trims
    'DRIVE_LEFT_PWM',           180     % left wheel trim (fast motor, removes right drift)
    'DRIVE_RIGHT_PWM',          255     % right wheel trim (slower motor, full power)
    'PIVOT_SPEED_PWM',          255     % pivots are untrimmed, full torque for the shell + caster
    'MOTOR_SPEED_MAX',          255     % drivers/motor_driver.h
    'BUZZER_WARNING_MS',        3000
    'DESYNC_PAUSE_MS',          1000
    'SERVO_REWARD_MS',          2000
    'MOTION_TIMEOUT_MS',        3000    % chart watchdog: > longest motion (1600 pivot + 900 step)
    'VISION_TIMEOUT_MS',        1500    % watchdog: laptop never answered
    'DISPLAY_PERIOD_TICKS',     50      % display_task: 50 x 10 ms = 500 ms
    'LEFT_RIGHT_MOVES_FORWARD', leftRightMovesForward
    % app/sm_types.h  game_state_t
    'SM_KEYPAD_LOCKED',         0
    'SM_READY',                 1
    'SM_MOVING_STEP',           2
    'SM_WAIT_VISION',           3
    'SM_DESYNC_PAUSE',          4
    'SM_MARKER_LOST',           5
    'SM_REWARD_SEQUENCE',       6
    'SM_WON',                   7
    % move_dir_t
    'MOVE_DIR_NONE',            0
    'MOVE_DIR_UP',              1
    'MOVE_DIR_DOWN',            2
    'MOVE_DIR_LEFT',            3
    'MOVE_DIR_RIGHT',           4
    % motor_cmd_type_t
    'MOTOR_CMD_STOP',           0
    'MOTOR_CMD_FWD_STEP',       1
    'MOTOR_CMD_BACK_STEP',      2
    'MOTOR_CMD_PIVOT_LEFT',     3
    'MOTOR_CMD_PIVOT_RIGHT',    4
    % vision_status_t
    'VISION_SYNCED',            0
    'VISION_DESYNC',            1
    'VISION_NOT_VISIBLE',       2
    % rgb_color_t (drivers/rgb_led_driver.h)
    'RGB_COLOR_OFF',            0
    'RGB_COLOR_RED',            1
    'RGB_COLOR_GREEN',          2
    'RGB_COLOR_BLUE',           3
    % sys_event_type_t values carried by MOTOR_EVT
    'EV_STEP_FINISHED',         12
    'EV_STEP_ABORTED',          13
    % ui_msg codes = Pico -> laptop protocol lines (comms/protocol.h)
    'MSG_NONE',                 0
    'MSG_OK_KEY',               1       % OK KEY
    'MSG_CODE_INVALID',         2       % ERR CODE_INVALID
    'MSG_AUTH_FAILED',          3       % ERR AUTH_FAILED
    'MSG_SYNCED',               4       % STATUS SYNCED
    'MSG_DESYNC',               5       % STATUS DESYNC
    'MSG_NOT_VISIBLE',          6       % STATUS NOT_VISIBLE
    'MSG_WIN',                  7       % WIN
    'MSG_ERR_BOUNDS',           8       % ERR OUT_OF_BOUNDS
    'MSG_ERR_BAD_CMD',          9       % ERR BAD_CMD
    'MSG_ERR_TIMEOUT',          10      % ERR TIMEOUT
    'MSG_ERR_WALL',             11      % ERR WALL_BLOCKED
    };
for k = 1:size(consts, 1)
    addData(ch, consts{k,1}, 'Constant', 'double', num2str(consts{k,2}));
end
end

function addMessages(ch)
% Local messages = FreeRTOS queues between tasks (default queue length 10).
names = {'STEP', 'MOTOR_EVT', 'CHECK', 'VISION_EVT', ...
         'WIN_CAR', 'WIN_ORB', 'WIN_REWARD', 'SERVO_DONE'};
for k = 1:numel(names)
    m = Stateflow.Message(ch);
    m.Name  = names{k};
    m.Scope = 'Local';
    trySet(m, 'DataType', 'double');
end
end

% ===========================================================================
% Region 1: CarDrive  ->  motor_task (prio 6)
% ===========================================================================
function buildCarDrive(ch)
cdr = addState(ch, 'CarDrive', [20 820 1160 360]);
trySet(cdr, 'ExecutionOrder', 1);

c0 = addState(cdr, sprintf('c0_Stopped\nen: car_stop();'), [40 925 150 70]);

mv  = addState(cdr, 'Moving', [210 860 430 300]);
c1  = addState(mv, sprintf(['c1_Driving\nen: motor_cmd = mcmd;\n' ...
      ' car_drive(wheel_speed_left(mcmd), wheel_speed_right(mcmd));']), [225 915 405 80]);
c1b = addState(mv, sprintf(['c1b_Forward\nen: motor_cmd = MOTOR_CMD_FWD_STEP;\n' ...
      ' car_drive(wheel_speed_left(MOTOR_CMD_FWD_STEP), wheel_speed_right(MOTOR_CMD_FWD_STEP));']), [225 1060 405 80]);

eg = addState(cdr, 'Endgame', [660 860 500 300]);
c2 = addState(eg, sprintf('c2_Halt\nen: car_stop();'), [680 935 130 70]);
c3 = addState(eg, sprintf(['c3_StepBack\nen: motor_cmd = MOTOR_CMD_BACK_STEP;\n' ...
      ' car_drive(wheel_speed_left(MOTOR_CMD_BACK_STEP), wheel_speed_right(MOTOR_CMD_BACK_STEP));']), [830 925 320 85]);
c4 = addState(eg, sprintf('c4_Parked\nen: car_stop();'), [900 1070 150 70]);

addDefault(cdr, c0);
addDefault(mv, c1);
addDefault(eg, c2);

% c0_Stopped waits on its queue (STEP / WIN_CAR). SERVO_DONE is drained here
% so a reward interrupted by reset never leaves a stale message behind.
addTrans(cdr, c0, eg, 'WIN_CAR[!r]', 1, 4, 8);
addTrans(cdr, c0, mv, 'STEP[!r]{mcmd = STEP.data; mdur = motion_duration(mcmd);}', 2, 2, 10);
addTrans(cdr, c0, c0, 'SERVO_DONE', 3, 5, 7);

% BIT_MOTION_ABORT: checked every 10 ms tick on the Moving border.
addTrans(cdr, mv, c0, '[r]', 1, 9, 1);
addTrans(cdr, mv, c0, '[!h]{MOTOR_EVT.data = EV_STEP_ABORTED; send(MOTOR_EVT);}', 2, 8, 3);
addTrans(mv, c1, c1b, 'after(mdur, msec)[needs_forward(mcmd)]', 1, 6, 0);
addTrans(cdr, c1, c0, 'after(mdur, msec){MOTOR_EVT.data = EV_STEP_FINISHED; send(MOTOR_EVT);}', 2, 10, 2);
addTrans(cdr, c1b, c0, 'after(STEP_FORWARD_MS, msec){MOTOR_EVT.data = EV_STEP_FINISHED; send(MOTOR_EVT);}', 1, 9, 5);

% Reward sequence: wait for the servo (task synchronization), then 1 step back.
addTrans(eg, c2, c3, 'SERVO_DONE', 1, 3, 9);
addTrans(eg, c3, c4, 'after(STEP_BACKWARD_MS, msec){MOTOR_EVT.data = EV_STEP_FINISHED; send(MOTOR_EVT);}', 1, 6, 0);
addTrans(cdr, eg, c0, '[r]', 1, 11, 1);
end

% ===========================================================================
% Region 2: OrbAuth  ->  sensor_task (prio 5, 20 ms) + bio-auth feedback
% ===========================================================================
function buildOrbAuth(ch)
ob = addState(ch, 'OrbAuth', [1210 20 680 420]);
trySet(ob, 'ExecutionOrder', 2);

nh = addState(ob, 'NoHand', [1240 80 320 330]);
o1 = addState(nh, sprintf('o1_Warning\nen: rgb_led_set_color(RGB_COLOR_RED);\n buzzer_on();'), [1265 130 285 75]);
o0 = addState(nh, sprintf('o0_Silent\nen: rgb_led_set_color(RGB_COLOR_RED);\n buzzer_off();'), [1265 300 285 75]);
o2 = addState(ob, sprintf('o2_HandOn\nen: rgb_led_set_color(RGB_COLOR_GREEN);\n buzzer_off();'), [1600 110 285 75]);
o3 = addState(ob, sprintf('o3_Won\nen: rgb_led_set_color(RGB_COLOR_BLUE);\n buzzer_off();'), [1600 300 285 75]);

addDefault(ob, nh);
addDefault(nh, o0);

addTrans(nh, o1, o0, 'after(BUZZER_WARNING_MS, msec)', 1, 6, 0);
% every(2, tick) = sensor_task period: 2 chart ticks x 10 ms = 20 ms.
addTrans(ob, nh, o3, 'WIN_ORB[!r]', 1, 4, 8);
addTrans(ob, nh, o2, 'every(2, tick)[h]', 2, 2, 9);
addTrans(ob, o2, o3, 'WIN_ORB[!r]', 1, 6, 0);
addTrans(ob, o2, o1, 'every(2, tick)[!h]', 2, 8, 3);
addTrans(ob, o3, o2, '[r && h]', 1, 1, 5);
addTrans(ob, o3, o0, '[r && !h]', 2, 9, 3);
end

% ===========================================================================
% Region 3: Vision  ->  comm_task (prio 4): CELL / LOST from the laptop
% ===========================================================================
function buildVision(ch)
vis = addState(ch, 'Vision', [1210 470 680 390]);
trySet(vis, 'ExecutionOrder', 3);

v0  = addState(vis, sprintf('v0_Waiting\nen: sync = 0;'), [1240 560 150 70]);
act = addState(vis, 'Active', [1420 500 450 350]);
v1  = addState(act, sprintf(['v1_Evaluating\nen: vstat = vision_check(exp_cell);\n' ...
      ' VISION_EVT.data = vstat;\n send(VISION_EVT);']), [1440 560 265 90]);
v2  = addState(act, sprintf('v2_Synced\nen: sync = 1;'), [1730 530 125 60]);
v3  = addState(act, sprintf('v3_Desync\nen: sync = 2;'), [1730 650 125 60]);
v4  = addState(act, sprintf('v4_Hidden\nen: sync = 3;'), [1440 750 200 70]);

addDefault(vis, v0);
addDefault(act, v1);

addTrans(vis, v0, v1, 'CHECK[!r]{exp_cell = CHECK.data;}', 1, 3, 9);
addTrans(act, v1, v2, '[vstat == VISION_SYNCED]', 1, 2, 9);
addTrans(act, v1, v3, '[vstat == VISION_DESYNC]', 2, 4, 9);
addTrans(act, v1, v4, '[vstat == VISION_NOT_VISIBLE]', 3, 7, 11);
addTrans(act, v2, v1, 'CHECK[!r]{exp_cell = CHECK.data;}', 1, 8, 2);
addTrans(act, v3, v1, 'CHECK[!r]{exp_cell = CHECK.data;}', 1, 10, 4);
addTrans(act, v4, v1, 'CHECK[!r]{exp_cell = CHECK.data;}', 1, 1, 5);
addTrans(act, v4, v1, '[v]', 2, 2, 4);
addTrans(vis, act, v0, '[r]', 1, 9, 3);
end

% ===========================================================================
% Region 4: GameFlow  ->  supervisor_task (prio 3) = app/state_machine.c
% ===========================================================================
function buildGameFlow(ch)
gf = addState(ch, 'GameFlow', [20 20 1160 770]);
trySet(gf, 'ExecutionOrder', 4);

z0  = addState(gf, sprintf('z0_Keypad\nen: ui = SM_KEYPAD_LOCKED;\n ui_msg = MSG_NONE;\n reset_pose();'), [40 330 200 90]);
ses = addState(gf, 'Session', [260 50 900 720]);
z1  = addState(ses, sprintf('z1_Denied\nen: ui = SM_KEYPAD_LOCKED;\n ui_msg = MSG_CODE_INVALID;'), [300 95 215 75]);
mz  = addState(ses, sprintf('Maze\nen: reset_pose();\n ui_msg = MSG_OK_KEY;'), [290 220 630 530]);
z2  = addState(mz, sprintf('z2_Ready\nen: ui = SM_READY;'), [330 310 170 60]);
z3  = addState(mz, sprintf('z3_AuthFailed\nen: ui = SM_READY;\n ui_msg = MSG_AUTH_FAILED;'), [690 300 210 75]);
z4  = addState(mz, sprintf('z4_Moving\nen: ui = SM_MOVING_STEP;\n STEP.data = req_cmd;\n send(STEP);'), [330 470 200 90]);
z5  = addState(mz, sprintf(['z5_Verifying\nen: ui = SM_WAIT_VISION;\n' ...
      ' CHECK.data = cell_index(pos_row, pos_col);\n send(CHECK);']), [600 470 310 90]);
z6  = addState(mz, sprintf('z6_DesyncPause\nen: ui = SM_DESYNC_PAUSE;\n ui_msg = MSG_DESYNC;\n snap_to_camera();'), [330 640 200 90]);
z8  = addState(mz, sprintf('z8_MarkerLost\nen: ui = SM_MARKER_LOST;\n ui_msg = MSG_NOT_VISIBLE;'), [660 650 225 75]);
z7  = addState(ses, sprintf(['z7_Win\nen: ui = SM_REWARD_SEQUENCE;\n send(WIN_CAR);\n' ...
      ' send(WIN_ORB);\n send(WIN_REWARD);']), [940 280 210 120]);
z9  = addState(ses, sprintf('z9_Won\nen: ui = SM_WON;\n ui_msg = MSG_WIN;'), [940 560 210 75]);

j = Stateflow.Junction(mz);
jp = j.Position;
jp.Center = [415 425];
jp.Radius = 7;
j.Position = jp;

addDefault(gf, z0);
addDefault(ses, z1);
addDefault(mz, z2);

% Phase 1: keypad. Stale MOTOR_EVT / VISION_EVT left over from a reset are
% drained here (the equivalent of resetting the FreeRTOS queues).
addTrans(gf, z0, mz, '[cmd_key > 0 && validate_code(cmd_key)]', 1, 3, 9);
addTrans(gf, z0, z1, '[cmd_key > 0 && !validate_code(cmd_key)]', 2, 1, 9);
addTrans(gf, z0, z0, 'MOTOR_EVT', 3, 5, 7);
addTrans(gf, z0, z0, 'VISION_EVT', 4, 8, 10);
addTrans(ses, z1, mz, '[cmd_key > 0 && validate_code(cmd_key)]', 1, 6, 0);
addTrans(ses, z1, z1, '[cmd_key > 0 && !validate_code(cmd_key)]', 2, 2, 4);

% Reset from anywhere inside the session (outer transition = highest priority).
addTrans(gf, ses, z0, '[r]', 1, 9, 2);

% Phase 2: ready / bio-auth gate / move planning.
% Same as reward_condition_met() in app/state_machine.c: limit switch +
% camera at END + virtual car at END.
addTrans(ses, z2, z7, sprintf('[l && v && is_end_cell(cam_row, cam_col)\n && is_end_cell(pos_row, pos_col)]'), 1, 1, 9);
addTrans(mz, z2, z8, '[!v]{CHECK.data = cell_index(pos_row, pos_col); send(CHECK);}', 2, 4, 11);
addTrans(mz, z2, z3, '[cmd_move != MOVE_DIR_NONE && !h]', 3, 2, 10);
addTrans(mz, z2, j,  '[cmd_move != MOVE_DIR_NONE && h]{plan_move(cmd_move);}', 4, 6, []);
addTrans(mz, j,  z4, '[move_ok]', 1, [], 0);
addTrans(mz, j,  z2, '', 2, [], 7);
addTrans(mz, z3, z2, '[h]', 1, 8, 4);

% Moving: wait on the motor queue; watchdog if the motor never answers.
addTrans(mz, z4, z5, 'MOTOR_EVT[MOTOR_EVT.data == EV_STEP_FINISHED]{commit_move();}', 1, 2, 10);
addTrans(mz, z4, z5, 'MOTOR_EVT[MOTOR_EVT.data == EV_STEP_ABORTED]{ui_msg = MSG_AUTH_FAILED;}', 2, 3, 9);
addTrans(mz, z4, z5, 'after(MOTION_TIMEOUT_MS, msec){ui_msg = MSG_ERR_TIMEOUT;}', 3, 4, 8);

% Phase 3: vision verification.
addTrans(mz, z5, z2, 'VISION_EVT[VISION_EVT.data == VISION_SYNCED]{ui_msg = MSG_SYNCED;}', 1, 11, 3);
addTrans(mz, z5, z6, 'VISION_EVT[VISION_EVT.data == VISION_DESYNC]', 2, 7, 2);
addTrans(mz, z5, z8, 'VISION_EVT[VISION_EVT.data == VISION_NOT_VISIBLE]', 3, 5, 1);
addTrans(mz, z5, z8, 'after(VISION_TIMEOUT_MS, msec){ui_msg = MSG_NOT_VISIBLE;}', 4, 6, 0);
addTrans(mz, z6, z2, 'after(DESYNC_PAUSE_MS, msec)', 1, 11, 7);
addTrans(mz, z8, z2, 'VISION_EVT[VISION_EVT.data == VISION_SYNCED]{ui_msg = MSG_SYNCED;}', 1, 10, 5);
addTrans(mz, z8, z6, 'VISION_EVT[VISION_EVT.data == VISION_DESYNC]', 2, 9, 3);
addTrans(mz, z8, z8, 'VISION_EVT[VISION_EVT.data == VISION_NOT_VISIBLE]', 3, 5, 7);

% Phase 4: reward sequence ends when the car has stepped back; like the
% firmware, the cell behind the car becomes the virtual position.
addTrans(ses, z7, z9, 'MOTOR_EVT[MOTOR_EVT.data == EV_STEP_FINISHED]{retreat_pose();}', 1, 6, 0);
end

% ===========================================================================
% Region 5: Reward  ->  feedback_task (prio 2): solenoid + servo
% ===========================================================================
function buildReward(ch)
rw = addState(ch, 'Reward', [1210 890 680 290]);
trySet(rw, 'ExecutionOrder', 5);

w0  = addState(rw, sprintf('w0_Armed\nen: electromagnet_hold();\n servo_set_angle(0);'), [1240 980 210 75]);
rel = addState(rw, 'Releasing', [1480 930 400 230]);
w1  = addState(rel, sprintf('w1_Drop\nen: electromagnet_release();\n servo_set_angle(90);'), [1495 1000 210 90]);
w2  = addState(rel, sprintf('w2_Done\nen: servo_set_angle(0);\n send(SERVO_DONE);'), [1715 1000 160 90]);

addDefault(rw, w0);
addDefault(rel, w1);

addTrans(rw, w0, rel, 'WIN_REWARD[!r]', 1, 2, 10);
addTrans(rel, w1, w2, 'after(SERVO_REWARD_MS, msec)', 1, 3, 9);
addTrans(rw, rel, w0, '[r]', 1, 8, 4);
end

% ===========================================================================
% Region 6: Display  ->  display_task (prio 1, 500 ms)
% ===========================================================================
function buildDisplay(ch)
dp = addState(ch, 'Display', [1920 20 320 300]);
trySet(dp, 'ExecutionOrder', 6);
% Two states + a guarded transition only - the same constructs the other
% regions already use. d_Wait counts chart ticks, d_Show refreshes the LCD
% for one tick, so the period is DISPLAY_PERIOD_TICKS x 10 ms = 500 ms
% (vTaskDelayUntil in display_task).
dw = addState(dp, sprintf('d_Wait\ndu: lcd_ticks = lcd_ticks + 1;'), [1950 80 250 70]);
ds = addState(dp, sprintf('d_Show\nen: lcd_ticks = 0;\n lcd_show(ui_msg);'), [1950 210 250 80]);
addDefault(dp, dw);
addTrans(dp, dw, ds, '[lcd_ticks >= DISPLAY_PERIOD_TICKS]', 1, 6, 0);
addTrans(dp, ds, dw, '', 1, 9, 3);
end

% ===========================================================================
% Functions (all with real logic)
% ===========================================================================
function addFunctions(ch)
xA = 1920; wA = 300;    % column A: HAL mirrors (drivers/*.h names)
xB = 2250; wB = 340;    % column B: state-machine logic (app/state_machine.c)
y0 = 390; dy = 55; h = 45;

% ---- Column A: same names as MS_03_Team_49_Code/drivers -----------------
addFcn(ch, 'car_drive(left_spd, right_spd)', [xA y0+0*dy wA h], {
    'function car_drive(left_spd, right_spd)'
    '% Mirrors car_drive() in drivers/motor_driver.c: signed speed per wheel,'
    '% negative = reverse, clamped to +/- MOTOR_SPEED_MAX.'
    'motor_l = min(max(left_spd, -MOTOR_SPEED_MAX), MOTOR_SPEED_MAX);'
    'motor_r = min(max(right_spd, -MOTOR_SPEED_MAX), MOTOR_SPEED_MAX);'
    }, {'left_spd', 'Input', 'double'; 'right_spd', 'Input', 'double'});

addFcn(ch, 'car_stop()', [xA y0+1*dy wA h], {
    'function car_stop()'
    '% Mirrors car_stop(): both wheels off, no motion command active.'
    'motor_cmd = MOTOR_CMD_STOP;'
    'motor_l = 0;'
    'motor_r = 0;'
    }, {});

addFcn(ch, 'spd = wheel_speed_left(cmd)', [xA y0+2*dy wA h], {
    'function spd = wheel_speed_left(cmd)'
    '% Left wheel speed for a motor_cmd_type_t. Straight steps go through'
    '% scale_trim_speed() in drivers/motor_driver.c: DRIVE_SPEED_PWM scaled by'
    '% the left trim. Pivots are untrimmed and match car_turn_left /'
    '% car_turn_right (left wheel back = pivot left).'
    'trimmed = round(DRIVE_SPEED_PWM * DRIVE_LEFT_PWM / DRIVE_SPEED_PWM);'
    'spd = 0;'
    'if cmd == MOTOR_CMD_FWD_STEP'
    '    spd = trimmed;'
    'elseif cmd == MOTOR_CMD_BACK_STEP'
    '    spd = -trimmed;'
    'elseif cmd == MOTOR_CMD_PIVOT_LEFT'
    '    spd = -PIVOT_SPEED_PWM;'
    'elseif cmd == MOTOR_CMD_PIVOT_RIGHT'
    '    spd = PIVOT_SPEED_PWM;'
    'end'
    }, {'cmd', 'Input', 'double'; 'spd', 'Output', 'double'});

addFcn(ch, 'spd = wheel_speed_right(cmd)', [xA y0+3*dy wA h], {
    'function spd = wheel_speed_right(cmd)'
    '% Right wheel speed for a motor_cmd_type_t (mirror of wheel_speed_left,'
    '% scaled by the right trim).'
    'trimmed = round(DRIVE_SPEED_PWM * DRIVE_RIGHT_PWM / DRIVE_SPEED_PWM);'
    'spd = 0;'
    'if cmd == MOTOR_CMD_FWD_STEP'
    '    spd = trimmed;'
    'elseif cmd == MOTOR_CMD_BACK_STEP'
    '    spd = -trimmed;'
    'elseif cmd == MOTOR_CMD_PIVOT_LEFT'
    '    spd = PIVOT_SPEED_PWM;'
    'elseif cmd == MOTOR_CMD_PIVOT_RIGHT'
    '    spd = -PIVOT_SPEED_PWM;'
    'end'
    }, {'cmd', 'Input', 'double'; 'spd', 'Output', 'double'});

addFcn(ch, 'rgb_led_set_color(color)', [xA y0+4*dy wA h], {
    'function rgb_led_set_color(color)'
    '% Mirrors rgb_led_set_color(): rgb_color_t 0 OFF, 1 RED, 2 GREEN, 3 BLUE ... 7 WHITE.'
    '% Out-of-range values are ignored instead of corrupting the output.'
    'if color >= RGB_COLOR_OFF && color <= 7 && color == floor(color)'
    '    rgb = color;'
    'end'
    }, {'color', 'Input', 'double'});

addFcn(ch, 'buzzer_on()', [xA y0+5*dy wA h], {
    'function buzzer_on()'
    '% Mirrors buzzer_on(): start the ~2 kHz tone on the passive piezo.'
    'buzzer = 1;'
    }, {});

addFcn(ch, 'buzzer_off()', [xA y0+6*dy wA h], {
    'function buzzer_off()'
    '% Mirrors buzzer_off(): silence the piezo.'
    'buzzer = 0;'
    }, {});

addFcn(ch, 'electromagnet_hold()', [xA y0+7*dy wA h], {
    'function electromagnet_hold()'
    '% Mirrors electromagnet_hold(): relay GP21 HIGH, solenoid energized (holds plate).'
    'magnet = 1;'
    }, {});

addFcn(ch, 'electromagnet_release()', [xA y0+8*dy wA h], {
    'function electromagnet_release()'
    '% Mirrors electromagnet_release(): relay GP21 LOW, reward plate drops.'
    'magnet = 0;'
    }, {});

addFcn(ch, 'servo_set_angle(deg)', [xA y0+9*dy wA h], {
    'function servo_set_angle(deg)'
    '% Mirrors servo_set_angle(): SG90 accepts 0..180 deg, so clamp.'
    'servo = min(max(deg, 0), 180);'
    }, {'deg', 'Input', 'double'});

addFcn(ch, 'lcd_show(msg)', [xA y0+10*dy wA h], {
    'function lcd_show(msg)'
    '% Mirrors lcd_update_line(): display_task copies the latest message'
    '% (xDisplayMailbox, overwrite semantics) to the LCD every 500 ms.'
    'lcd_msg = msg;'
    }, {'msg', 'Input', 'double'});

% ---- Column B: state-machine logic (app/state_machine.c) ----------------
addFcn(ch, 'ok = validate_code(code)', [xB y0+0*dy wB h], {
    'function ok = validate_code(code)'
    '% Phase 1: the code must be a whole number 0..9999 equal to CLUE_CODE'
    '% ("4915" in app/config.h). Anything else is CODE INVALID.'
    'ok = false;'
    'if code >= 0 && code <= 9999 && code == floor(code)'
    '    ok = (code == CLUE_CODE);'
    'end'
    }, {'code', 'Input', 'double'; 'ok', 'Output', 'boolean'});

addFcn(ch, 'plan_move(mv)', [xB y0+1*dy wB h], {
    'function plan_move(mv)'
    '% Phase 2: car-relative move planning (Decision L3). Computes the pose the'
    '% car will have after the step. The virtual pose is only committed when'
    '% the motor task reports EV_STEP_FINISHED (commit_move).'
    'dr = [-1 0 1 0];   % row step for heading N E S W'
    'dc = [0 1 0 -1];   % col step for heading N E S W'
    'nr = pos_row;'
    'nc = pos_col;'
    'nh = pos_heading;'
    'cmd = MOTOR_CMD_STOP;'
    'valid = true;'
    'if mv == MOVE_DIR_UP'
    '    cmd = MOTOR_CMD_FWD_STEP;'
    '    nr = pos_row + dr(pos_heading + 1);'
    '    nc = pos_col + dc(pos_heading + 1);'
    'elseif mv == MOVE_DIR_DOWN'
    '    cmd = MOTOR_CMD_BACK_STEP;'
    '    nr = pos_row - dr(pos_heading + 1);'
    '    nc = pos_col - dc(pos_heading + 1);'
    'elseif mv == MOVE_DIR_LEFT || mv == MOVE_DIR_RIGHT'
    '    if mv == MOVE_DIR_LEFT'
    '        cmd = MOTOR_CMD_PIVOT_LEFT;'
    '        nh = mod(pos_heading + 3, 4);'
    '    else'
    '        cmd = MOTOR_CMD_PIVOT_RIGHT;'
    '        nh = mod(pos_heading + 1, 4);'
    '    end'
    '    if LEFT_RIGHT_MOVES_FORWARD ~= 0'
    '        nr = pos_row + dr(nh + 1);'
    '        nc = pos_col + dc(nh + 1);'
    '    end'
    'else'
    '    valid = false;'
    'end'
    '% Internal foam walls = MAZE_WALLS_INIT in app/config.h, one row per wall:'
    '% [r1 c1 r2 c2] = the two cells it separates (checked in both directions).'
    'walls = [1 1 2 1; 0 0 0 1];'
    'blocked = false;'
    'for k = 1:size(walls, 1)'
    '    if (pos_row == walls(k,1) && pos_col == walls(k,2) && nr == walls(k,3) && nc == walls(k,4)) ...'
    '            || (pos_row == walls(k,3) && pos_col == walls(k,4) && nr == walls(k,1) && nc == walls(k,2))'
    '        blocked = true;'
    '    end'
    'end'
    'outside = nr < 0 || nr > MAZE_ROWS - 1 || nc < 0 || nc > MAZE_COLS - 1;'
    'atEnd = pos_row == END_ROW && pos_col == END_COL;'
    'move_ok = false;'
    'if ~valid'
    '    ui_msg = MSG_ERR_BAD_CMD;'
    'elseif outside && mv == MOVE_DIR_UP && atEnd'
    '    % Like calculate_move(): inside the END cell UP may inch forward past the'
    '    % grid edge so the car can press the limit switch. The cell does not change.'
    '    tgt_row = pos_row;'
    '    tgt_col = pos_col;'
    '    tgt_heading = pos_heading;'
    '    req_cmd = cmd;'
    '    move_ok = true;'
    'elseif outside'
    '    ui_msg = MSG_ERR_BOUNDS;'
    'elseif blocked'
    '    ui_msg = MSG_ERR_WALL;'
    'else'
    '    tgt_row = nr;'
    '    tgt_col = nc;'
    '    tgt_heading = nh;'
    '    req_cmd = cmd;'
    '    move_ok = true;'
    'end'
    }, {'mv', 'Input', 'double'});

addFcn(ch, 'commit_move()', [xB y0+2*dy wB h], {
    'function commit_move()'
    '% The step finished: the planned pose becomes the virtual pose.'
    'pos_row = tgt_row;'
    'pos_col = tgt_col;'
    'pos_heading = tgt_heading;'
    }, {});

addFcn(ch, 'reset_pose()', [xB y0+3*dy wB h], {
    'function reset_pose()'
    '% Decision L4: software reset puts the virtual car back on START.'
    'pos_row = START_ROW;'
    'pos_col = START_COL;'
    'pos_heading = START_HEADING;'
    'tgt_row = START_ROW;'
    'tgt_col = START_COL;'
    'tgt_heading = START_HEADING;'
    }, {});

addFcn(ch, 'snap_to_camera()', [xB y0+4*dy wB h], {
    'function snap_to_camera()'
    '% DESYNC recovery: the virtual icon snaps to the camera-measured cell.'
    '% Only in-grid readings are accepted (vision_check already filtered them).'
    'if cam_row >= 0 && cam_row <= MAZE_ROWS - 1 && cam_col >= 0 && cam_col <= MAZE_COLS - 1'
    '    pos_row = cam_row;'
    '    pos_col = cam_col;'
    'end'
    }, {});

addFcn(ch, 'ok = is_end_cell(qr, qc)', [xB y0+5*dy wB h], {
    'function ok = is_end_cell(qr, qc)'
    '% Phase 4: is the camera-reported cell the maze END cell?'
    'ok = (qr == END_ROW && qc == END_COL);'
    }, {'qr', 'Input', 'double'; 'qc', 'Input', 'double'; 'ok', 'Output', 'boolean'});

addFcn(ch, 'idx = cell_index(qr, qc)', [xB y0+6*dy wB h], {
    'function idx = cell_index(qr, qc)'
    '% Row-major cell number, (0,0) = top-left, used as the CHECK payload.'
    'idx = qr * MAZE_COLS + qc;'
    }, {'qr', 'Input', 'double'; 'qc', 'Input', 'double'; 'idx', 'Output', 'double'});

addFcn(ch, 'status = vision_check(expected)', [xB y0+7*dy wB h], {
    'function status = vision_check(expected)'
    '% AI twist: compare the ArUco cell with the expected virtual cell.'
    '% A missed detection or an out-of-grid / non-integer reading counts as'
    '% NOT VISIBLE, so a bad camera frame can never move the virtual car.'
    'if ~v'
    '    status = VISION_NOT_VISIBLE;'
    'elseif cam_row < 0 || cam_row > MAZE_ROWS - 1 || cam_col < 0 || cam_col > MAZE_COLS - 1 ...'
    '        || cam_row ~= floor(cam_row) || cam_col ~= floor(cam_col)'
    '    status = VISION_NOT_VISIBLE;'
    'elseif cam_row * MAZE_COLS + cam_col == expected'
    '    status = VISION_SYNCED;'
    'else'
    '    status = VISION_DESYNC;'
    'end'
    }, {'expected', 'Input', 'double'; 'status', 'Output', 'double'});

addFcn(ch, 'ms = motion_duration(cmd)', [xB y0+8*dy wB h], {
    'function ms = motion_duration(cmd)'
    '% Calibrated step / pivot times from app/config.h.'
    'ms = 0;'
    'if cmd == MOTOR_CMD_FWD_STEP'
    '    ms = STEP_FORWARD_MS;'
    'elseif cmd == MOTOR_CMD_BACK_STEP'
    '    ms = STEP_BACKWARD_MS;'
    'elseif cmd == MOTOR_CMD_PIVOT_LEFT'
    '    ms = PIVOT_LEFT_90_DEG_MS;'
    'elseif cmd == MOTOR_CMD_PIVOT_RIGHT'
    '    ms = PIVOT_RIGHT_90_DEG_MS;'
    'end'
    }, {'cmd', 'Input', 'double'; 'ms', 'Output', 'double'});

addFcn(ch, 'yes = needs_forward(cmd)', [xB y0+9*dy wB h], {
    'function yes = needs_forward(cmd)'
    '% True when a pivot must be followed by one cell forward'
    '% (only if the team switches LEFT_RIGHT_MOVES_FORWARD to 1).'
    'yes = LEFT_RIGHT_MOVES_FORWARD ~= 0 && ...'
    '      (cmd == MOTOR_CMD_PIVOT_LEFT || cmd == MOTOR_CMD_PIVOT_RIGHT);'
    }, {'cmd', 'Input', 'double'; 'yes', 'Output', 'boolean'});

addFcn(ch, 'retreat_pose()', [xB y0+10*dy wB h], {
    'function retreat_pose()'
    '% Phase 4: after the reward the car has backed up one cell. Mirrors the'
    '% SM_REWARD_SEQUENCE step back in app/state_machine.c: the cell behind the'
    '% car becomes the virtual position if it is inside the grid and not behind'
    '% a wall, otherwise the car is still in the END cell. Heading is unchanged.'
    'dr = [-1 0 1 0];   % row step for heading N E S W'
    'dc = [0 1 0 -1];   % col step for heading N E S W'
    'nr = pos_row - dr(pos_heading + 1);'
    'nc = pos_col - dc(pos_heading + 1);'
    'walls = [1 1 2 1; 0 0 0 1];   % MAZE_WALLS_INIT (same table as plan_move)'
    'blocked = nr < 0 || nr > MAZE_ROWS - 1 || nc < 0 || nc > MAZE_COLS - 1;'
    'for k = 1:size(walls, 1)'
    '    if (pos_row == walls(k,1) && pos_col == walls(k,2) && nr == walls(k,3) && nc == walls(k,4)) ...'
    '            || (pos_row == walls(k,3) && pos_col == walls(k,4) && nr == walls(k,1) && nc == walls(k,2))'
    '        blocked = true;'
    '    end'
    'end'
    'if ~blocked'
    '    pos_row = nr;'
    '    pos_col = nc;'
    'end'
    }, {});
end

% ===========================================================================
% Note boxes
% ===========================================================================
function addNotes(ch)
addNote(ch, [1920 345 300 35], 'HAL functions (same names as MS_03_Team_49_Code/drivers)');
addNote(ch, [2250 345 340 35], 'State-machine functions (mirror app/state_machine.c)');

txt = joinLines({
    'LOGIC GRID CAR (MS_03) - the MS_02 chart, completed. Same Moore style as MS_02: output inside the state, input guard on the arrow, arrow from nowhere = initial state, ! = NOT.'
    'MAZE (app/config.h): 3 rows x 2 cols, START (2,1) facing N, END (0,0). Internal walls between (1,1)-(2,1) and (0,0)-(0,1). Forward / back step 900 ms at L 180 / R 255 PWM (wheel trims), pivot left 1600 ms / right 850 ms at 255 PWM.'
    'RTOS SCHEDULING: chart step 10 ms = motor_task tick. Region execution order = FreeRTOS priority (highest first): 1 CarDrive = motor_task (prio 6) | 2 OrbAuth = sensor_task (prio 5, every(2,tick) = 20 ms) | 3 Vision = comm_task (prio 4) | 4 GameFlow = supervisor_task (prio 3) | 5 Reward = feedback_task (prio 2) | 6 Display = display_task (prio 1, counter of 50 ticks = 500 ms).'
    'Messages = FreeRTOS queues (length 10): STEP = xMotorQueue | MOTOR_EVT, VISION_EVT = xEventQueue (data = sys_event_type_t / vision_status_t) | CHECK = STEP_DONE line to the laptop | WIN_CAR, WIN_ORB, WIN_REWARD, SERVO_DONE = feedback queue / servo timer. after(..., msec) = FreeRTOS software timers (3 s buzzer, 1 s desync, 2 s servo, watchdogs). Every output has exactly one owner region (no shared globals).'
    'U: cmd_key = KEY code (0 = none) | cmd_move = MOVE 1 U, 2 D, 3 L, 4 R | h hand on orb | l limit switch | r reset | v ArUco visible | cam_row, cam_col = CELL r c from the laptop.'
    'Y: ui = game_state_t (0 KEYPAD .. 7 WON) | ui_msg: 1 OK KEY, 2 CODE INVALID: ACCESS DENIED., 3 AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE., 4 SYNCED, 5 DESYNC DETECTED, 6 car NOT VISIBLE, 7 You have successfully completed the maze!, 8 ERR OUT_OF_BOUNDS, 9 ERR BAD_CMD, 10 ERR TIMEOUT, 11 ERR WALL_BLOCKED | sync 1 SYNCED, 2 DESYNC, 3 NOT VISIBLE | rgb 1 red, 2 green, 3 blue | buzzer | motor_cmd + motor_l/motor_r (car_drive) | magnet | servo (deg) | pos_row, pos_col, pos_heading (0 N, 1 E, 2 S, 3 W) | lcd_msg.'
    'LEFT / RIGHT = pivot 90 deg in place (LEFT_RIGHT_MOVES_FORWARD = 0). Set it to 1 in build_ms03_diagram.m for pivot + one cell forward.'
    });
addNote(ch, [20 1215 2570 230], txt);
end

% ===========================================================================
% Simulink harness: built-in test scenario -> chart -> logged outports
% ===========================================================================
function buildHarness(mdl)
inputs   = {'cmd_key', 'cmd_move', 'h', 'l', 'r', 'v', 'cam_row', 'cam_col'};
outputs  = {'ui', 'ui_msg', 'sync', 'rgb', 'buzzer', 'motor_cmd', 'motor_l', ...
            'motor_r', 'magnet', 'servo', 'pos_row', 'pos_col', 'pos_heading', ...
            'lcd_msg', 'lcd_ticks'};

for k = 1:numel(inputs)
    blk = ['in_' inputs{k}];
    y = 40 + (k-1)*70;
    add_block('simulink/Sources/From Workspace', [mdl '/' blk], ...
        'VariableName', ['sc_' inputs{k}], 'SampleTime', '0.01', ...
        'Interpolate', 'off', 'OutputAfterFinalValue', 'Holding final value', ...
        'Position', [40 y 170 y+30]);
    add_line(mdl, [blk '/1'], sprintf('LogicGridCar/%d', k), 'autorouting', 'on');
end
for k = 1:numel(outputs)
    y = 35 + (k-1)*40;
    add_block('simulink/Sinks/Out1', [mdl '/' outputs{k}], 'Position', [720 y 750 y+14]);
    % Explicit port number (not just block-creation order) so the Dataset's
    % element order is deterministic across MATLAB releases.
    set_param([mdl '/' outputs{k}], 'Port', num2str(k));
    add_line(mdl, sprintf('LogicGridCar/%d', k), [outputs{k} '/1'], 'autorouting', 'on');
end

set_param(mdl, 'SolverType', 'Fixed-step');
set_param(mdl, 'Solver', 'FixedStepDiscrete', 'FixedStep', '0.01', 'StopTime', '24');
set_param(mdl, 'SaveOutput', 'on', 'OutputSaveName', 'yout', 'SaveFormat', 'Dataset');
trySetParam(mdl, 'ReturnWorkspaceOutputs', 'on');
set_param(mdl, 'InitFcn', scenarioInitFcn());
end

function code = scenarioInitFcn()
% Timeline of the built-in test (seconds). Pulses last exactly one 10 ms
% sample; edges sit half a sample early so float rounding cannot skip them.
[t, x] = pulses([0.5 1111; 1.0 4915]);                         S.cmd_key  = {t, x, false};
% Route on the 3x2 maze: START (2,1) N -> LEFT (W) -> UP (2,0) -> RIGHT (N)
% -> UP (1,0) -> UP (0,0) END, the reverse of the firmware's auto-reset path.
[t, x] = pulses([2.0 1; 3.0 1; 3.3 2; 3.6 9; 4.0 3; 6.0 1; 7.5 4; ...
                 8.8 1; 10.2 1; 11.0 1; 15.2 1; 16.6 1; 17.8 1]); S.cmd_move = {t, x, false};
[t, x] = steps(0, [2.5 1; 11.3 0; 14.7 1]);                    S.h        = {t, x, true};
[t, x] = steps(0, [18.2 1; 21.2 0]);                           S.l        = {t, x, true};
[t, x] = steps(0, [23.0 1; 23.05 0]);                          S.r        = {t, x, true};
[t, x] = steps(0, [1.5 1; 12.0 0; 12.5 1]);                    S.v        = {t, x, true};
[t, x] = steps(2, [15.6 1; 17.0 0]);                           S.cam_row  = {t, x, false};
[t, x] = steps(1, [6.5 0]);                                    S.cam_col  = {t, x, false};

lines = {
    '% MS_03 Logic Grid Car - built-in test scenario (generated by stateflow/build_ms03_diagram.m).'
    '% 3x2 maze, START (2,1) facing N, END (0,0), walls (1,1)-(2,1) and (0,0)-(0,1).'
    '%  0.5 wrong code 1111 | 1.0 code 4915 (camera not seen yet) | 1.5 marker visible'
    '%  2.0 UP without hand -> AUTH FAILED | 2.5 hand on orb | 3.0 UP into wall (1,1)-(2,1) -> WALL BLOCKED'
    '%  3.3 DOWN off the grid -> OUT_OF_BOUNDS | 3.6 bad command 9 | 4.0 LEFT (1600 ms) -> W'
    '%  6.0 UP -> (2,0) | 7.5 RIGHT (850 ms) -> N | 8.8 UP, wheels slip, camera still (2,0) -> DESYNC'
    '%  10.2 UP during desync pause (ignored) | 11.0 UP, hand removed at 11.3 -> step aborted + 3 s buzzer'
    '%  12.0-12.5 marker lost | 14.7 hand back | 15.2 UP -> (1,0) | 16.6 UP -> (0,0) END'
    '%  17.8 UP inside END (inch to the switch), limit switch 18.2 -> reward + step back to (1,0) | 23.0 reset'
    };
f = fieldnames(S);
for k = 1:numel(f)
    c = S.(f{k});
    vals = mat2str(c{2}(:), 10);
    if c{3}
        vals = ['logical(' vals ')'];
    end
    lines{end+1} = sprintf('sc_%s = timeseries(%s, %s);', f{k}, vals, mat2str(c{1}(:), 10)); %#ok<AGROW>
end
code = joinLines(lines);
end

function [t, x] = pulses(P)
t = 0; x = 0;
for k = 1:size(P, 1)
    t = [t; P(k,1) - 0.005; P(k,1) + 0.005]; %#ok<AGROW>
    x = [x; P(k,2); 0];                      %#ok<AGROW>
end
end

function [t, x] = steps(x0, S)
t = [0; S(:,1) - 0.005];
x = [x0; S(:,2)];
end

% ===========================================================================
% Small helpers
% ===========================================================================
function d = addData(parent, name, scope, dtype, init)
d = Stateflow.Data(parent);
d.Name = name;
d.Scope = scope;
d.DataType = dtype;
if ~isempty(init)
    d.Props.InitialValue = init;
end
end

function s = addState(parent, label, pos)
s = Stateflow.State(parent);
s.LabelString = label;
s.Position = pos;
end

function t = addDefault(parent, dst)
p = dst.Position;
t = Stateflow.Transition(parent);
t.Destination = dst;
t.DestinationOClock = 0;
x = p(1) + p(3)/2;
t.SourceEndpoint = [x, p(2) - 24];
trySet(t, 'MidPoint', [x, p(2) - 12]);
end

function t = addTrans(parent, src, dst, label, order, srcOC, dstOC)
t = Stateflow.Transition(parent);
t.Source = src;
t.Destination = dst;
if ~isempty(srcOC)
    trySet(t, 'SourceOClock', srcOC);
end
if ~isempty(dstOC)
    trySet(t, 'DestinationOClock', dstOC);
end
if ~isempty(label)
    t.LabelString = label;
end
if ~isempty(order)
    trySet(t, 'ExecutionOrder', order);
end
end

function f = addFcn(ch, label, pos, codeLines, args)
f = Stateflow.EMFunction(ch);
f.LabelString = label;
f.Position = pos;
f.Script = joinLines(codeLines);
for k = 1:size(args, 1)
    d = f.find('-isa', 'Stateflow.Data', 'Name', args{k,1});
    if isempty(d)
        d = Stateflow.Data(f);
        d.Name = args{k,1};
        d.Scope = args{k,2};
    end
    d.DataType = args{k,3};
end
end

function addNote(ch, pos, txt)
a = Stateflow.Annotation(ch);
a.Text = txt;
a.Position = pos;
end

function s = joinLines(c)
s = strjoin(reshape(c, 1, []), newline);
end

function trySet(obj, prop, val)
try
    obj.(prop) = val;
catch err
    fprintf(2, '  note: could not set %s on %s (%s)\n', prop, class(obj), err.message);
end
end

function trySetParam(mdl, prm, val)
try
    set_param(mdl, prm, val);
catch err
    fprintf(2, '  note: could not set model parameter %s (%s)\n', prm, err.message);
end
end
