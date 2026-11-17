%% ========================================================================
%  CSEN701 - Embedded Systems Architecture | Milestone 2 (MS_02)
%  Team 49 - Project 3: Logic Grid Car
%  Automated Stateflow generator  ->  MS_02_Team_49_Diagram.slx
%  ========================================================================
%  HOW TO USE
%    1. Open MATLAB (desktop or MATLAB Online) with Simulink + Stateflow.
%    2. Put this file in the folder where you want the .slx, press "Run".
%    3. The model opens. Press "Run" in Simulink, then change the Constant
%       blocks on the left (orb_sensor, cmd_dir, start_btn ...) while it
%       runs to watch the statechart react (pacing = real time).
%
%  CONCEPTS (Lecture 09 + Tutorial 6) AND WHERE THEY APPEAR
%    Mealy + Moore : entry:/exit: actions inside states (Moore) AND
%                    [condition]{action} on transitions (Mealy).
%    Hierarchy     : Orb_Monitor, Phase1_Keypad_Lock, Game_Session,
%                    Active_Maze_Navigation, Executing_Step,
%                    Wait_Vision_Verdict, Endgame_Reward, Verdict,
%                    UI_Game_Screens, UI_Maze_Screen ...
%                    -> ONE arrow from a superstate border replaces one
%                       arrow per substate (e.g. [reset_btn] leaves
%                       Game_Session from ANY substate, like the [onHook]
%                       arrow of the telephone example in Tutorial 6).
%    Orthogonality : the chart is split into 4 AND regions (dashed lines):
%                    Bio_Auth | Game_Controller | Vision_Verification |
%                    UI_Display  ->  3+..+.. states instead of the product.
%    Concurrency   : all 4 regions are active at the same time; Stateflow
%                    runs them in order 1,2,3,4 inside each time step.
%    Broadcasting  : local events produced in one region trigger arrows in
%                    another (EV_STEP_DONE, EV_SYNCED, EV_DESYNC,
%                    EV_CAR_HIDDEN, EV_ENDGAME, EV_GAME_COMPLETE, EV_RESET,
%                    EV_MAZE_UNLOCKED, EV_CODE_INVALID, EV_CMD_REJECTED).
%    in(state)     : movement guard in(Bio_Auth.Orb_Monitor.Orb_Active).
%    after(t,sec)  : buzzer 3 s, step 1 s, desync pause 1 s, servo 2 s.
%  ========================================================================

clear; clc;

modelName = 'MS_02_Team_49_Diagram';
outDir    = fileparts(mfilename('fullpath'));
if isempty(outDir), outDir = pwd; end
outFile   = fullfile(outDir, [modelName '.slx']);

if bdIsLoaded(modelName), close_system(modelName, 0); end
if exist(outFile, 'file'), delete(outFile); end

%% ------------------------------------------------------------------------
%  0. CREATE MODEL + CHART
%  ------------------------------------------------------------------------
sfnew(modelName);
rt = sfroot;
m  = rt.find('-isa', 'Simulink.BlockDiagram', 'Name', modelName);
ch = m.find('-isa', 'Stateflow.Chart');
ch.Name           = 'Logic_Grid_Car';
ch.ActionLanguage = 'MATLAB';          % allows ~=, ~, true/false
ch.Decomposition  = 'PARALLEL_AND';    % 4 orthogonal regions
ch.ChartUpdate    = 'DISCRETE';        % needed for after(t, sec)
ch.SampleTime     = '0.05';
trySet(ch, 'UserSpecifiedStateTransitionExecutionOrder', true);
try ch.StateFont.Size = 10; ch.TransitionFont.Size = 10; catch, end

%% ------------------------------------------------------------------------
%  1. SYMBOLS: inputs (U), outputs (Y), locals, constants, events
%  ------------------------------------------------------------------------
% Inputs (sensors + web UI + overhead camera)
addData(ch, 'keypad_code',    'Input', 'uint16');   % 4-digit code typed on web keypad
addData(ch, 'start_btn',      'Input', 'boolean');  % web START button
addData(ch, 'orb_sensor',     'Input', 'boolean');  % capacitive touch orb (GP15)
addData(ch, 'cmd_dir',        'Input', 'uint8');    % 0 none,1 UP,2 DOWN,3 LEFT,4 RIGHT
addData(ch, 'limit_switch',   'Input', 'boolean');  % maze END limit switch (GP16)
addData(ch, 'reset_btn',      'Input', 'boolean');  % reset push button (GP28)
addData(ch, 'marker_visible', 'Input', 'boolean');  % ArUco marker detected by camera
addData(ch, 'cam_row',        'Input', 'uint8');    % camera-measured cell
addData(ch, 'cam_col',        'Input', 'uint8');

% Outputs (actuators + UI)
addData(ch, 'motor_cmd',      'Output', 'uint8');   % MOTOR_* codes -> L298N driver
addData(ch, 'rgb_color',      'Output', 'uint8');   % LED_* codes   -> RGB LED
addData(ch, 'buzzer_on',      'Output', 'boolean'); % buzzer (GP6)
addData(ch, 'electromagnet',  'Output', 'boolean'); % relay (GP21): true = holding plate
addData(ch, 'servo_angle',    'Output', 'uint8');   % reward servo (GP17)
addData(ch, 'virt_row',       'Output', 'uint8');   % virtual car cell on web grid
addData(ch, 'virt_col',       'Output', 'uint8');
addData(ch, 'ui_msg',         'Output', 'uint8');   % web/LCD message code (see legend)

% Local data (computed by the vision region)
addData(ch, 'in_sync', 'Local', 'boolean');
addData(ch, 'at_end',  'Local', 'boolean');

% Constants (Tutorial 6: "each name is Input, Output or Constant")
addConst(ch, 'CORRECT_CODE',  'uint16', '4915');
addConst(ch, 'START_ROW',     'uint8',  '0');
addConst(ch, 'START_COL',     'uint8',  '0');
addConst(ch, 'END_ROW',       'uint8',  '3');
addConst(ch, 'END_COL',       'uint8',  '3');
addConst(ch, 'LED_RED',       'uint8',  '1');
addConst(ch, 'LED_GREEN',     'uint8',  '2');
addConst(ch, 'LED_BLUE',      'uint8',  '3');
addConst(ch, 'MOTOR_STOP',    'uint8',  '0');
addConst(ch, 'MOTOR_UP',      'uint8',  '1');
addConst(ch, 'MOTOR_DOWN',    'uint8',  '2');
addConst(ch, 'MOTOR_LEFT',    'uint8',  '3');
addConst(ch, 'MOTOR_RIGHT',   'uint8',  '4');
addConst(ch, 'MOTOR_REVERSE', 'uint8',  '5');

% Local broadcast events
evNames = {'EV_CODE_INVALID', 'EV_MAZE_UNLOCKED', 'EV_CMD_REJECTED', ...
           'EV_STEP_DONE', 'EV_SYNCED', 'EV_DESYNC', 'EV_CAR_HIDDEN', ...
           'EV_ENDGAME', 'EV_GAME_COMPLETE', 'EV_RESET'};
for i = 1:numel(evNames)
    ev = Stateflow.Event(ch);
    ev.Name  = evNames{i};
    ev.Scope = 'Local';
end

%% ========================================================================
%  REGION 1 : BIO-AUTHENTICATION (owns rgb_color + buzzer_on)
%  ========================================================================
r1 = mkState(ch, 'Bio_Auth', [20 20 640 370]);
r1.ExecutionOrder = 1;

mon = mkState(r1, 'Orb_Monitor', [40 65 600 230]);

orbOff = mkState(mon, L('Orb_Inactive', ...
    'entry: rgb_color = LED_RED;', 'buzzer_on = false;'), [60 115 170 80]);
orbOn  = mkState(mon, L('Orb_Active', ...
    'entry: rgb_color = LED_GREEN;', 'buzzer_on = false;'), [450 115 170 80]);
orbLost = mkState(mon, L('Auth_Lost_Warning', ...
    'entry: rgb_color = LED_RED;', 'buzzer_on = true;', ...
    'exit: buzzer_on = false;'), [245 205 190 80]);

won = mkState(r1, L('Game_Won', ...
    'entry: rgb_color = LED_BLUE; buzzer_on = false;'), [180 315 320 60]);

addDefault(r1,  mon);
addDefault(mon, orbOff);                   % power-up: red, NO buzzer
addT(orbOff,  orbOn,   '[orb_sensor]',     'src', 2,  'dst', 10, 'lbl', [300 118]);
addT(orbOn,   orbLost, '[~orb_sensor]',    'src', 7,  'dst', 2,  'lbl', [445 215]);
addT(orbLost, orbOff,  'after(3, sec)',    'src', 9,  'dst', 5,  'lbl', [130 230]);
addT(orbLost, orbOn,   '[orb_sensor]',     'src', 1,  'dst', 8,  'lbl', [420 175]);
addT(mon, won, 'EV_ENDGAME', 'src', 5, 'dst', 1, 'lbl', [460 297]);
addT(won, mon, 'EV_RESET',   'src', 11,'dst', 7, 'lbl', [120 297]);

%% ========================================================================
%  REGION 2 : GAME + MOBILITY CONTROLLER
%             (owns motor_cmd, electromagnet, servo_angle, virt_row/col)
%  ========================================================================
r2 = mkState(ch, 'Game_Controller', [680 20 1170 840]);
r2.ExecutionOrder = 2;

% ---------- Phase 1: keypad lock -----------------------------------------
p1 = mkState(r2, L('Phase1_Keypad_Lock', ...
    'entry: motor_cmd = MOTOR_STOP; electromagnet = true; servo_angle = 0;', ...
    'virt_row = START_ROW; virt_col = START_COL;'), [700 60 760 175]);
awaitCode = mkState(p1, 'Awaiting_Code', [730 130 200 70]);
denied    = mkState(p1, 'Access_Denied', [1200 130 220 70]);

% ---------- Game session (Phase 2, 3, 4) ---------------------------------
gs  = mkState(r2, 'Game_Session', [700 270 1130 570]);
amn = mkState(gs, 'Active_Maze_Navigation', [720 310 1090 345]);

rej   = mkState(amn, 'Command_Rejected', [745 360 210 50]);
idle  = mkState(amn, L('Idle_Ready', 'entry: motor_cmd = MOTOR_STOP;'), [1105 360 250 55]);
desyn = mkState(amn, L('Desync_Recovery', ...
    'entry: virt_row = cam_row;', 'virt_col = cam_col;'), [745 480 210 75]);

wvv     = mkState(amn, 'Wait_Vision_Verdict', [1095 460 270 175]);
awaitV  = mkState(wvv, 'Awaiting_Verdict',  [1115 500 230 45]);
mLost   = mkState(wvv, 'Marker_Lost_Pause', [1115 570 230 50]);

ex = mkState(amn, L('Executing_Step', 'exit: motor_cmd = MOTOR_STOP;'), [1490 340 300 300]);
sUp = mkState(ex, L('Step_Up',    'entry: motor_cmd = MOTOR_UP;',    'virt_row = virt_row - 1;'), [1585 385 195 52]);
sDn = mkState(ex, L('Step_Down',  'entry: motor_cmd = MOTOR_DOWN;',  'virt_row = virt_row + 1;'), [1585 445 195 52]);
sLt = mkState(ex, L('Step_Left',  'entry: motor_cmd = MOTOR_LEFT;',  'virt_col = virt_col - 1;'), [1585 505 195 52]);
sRt = mkState(ex, L('Step_Right', 'entry: motor_cmd = MOTOR_RIGHT;', 'virt_col = virt_col + 1;'), [1585 565 195 52]);

eg = mkState(gs, 'Endgame_Reward', [720 690 1090 135]);
rel = mkState(eg, L('Release_Reward', ...
    'entry: motor_cmd = MOTOR_STOP; electromagnet = false;', ...
    'servo_angle = 90; virt_row = END_ROW; virt_col = END_COL;', ...
    'exit: servo_angle = 0;'), [745 725 330 90]);
back = mkState(eg, L('Step_Back_Reveal', ...
    'entry: motor_cmd = MOTOR_REVERSE;', 'exit: motor_cmd = MOTOR_STOP;'), [1190 735 270 65]);
done = mkState(eg, 'Maze_Completed', [1610 740 180 55]);

% ---------- defaults ------------------------------------------------------
addDefault(r2,  p1);
addDefault(p1,  awaitCode);
addDefault(gs,  amn);
addDefault(amn, idle, 'x', 1320);
addDefault(wvv, awaitV);
addDefault(eg,  rel);
% Conditional default transitions: the pressed arrow picks the substate
addDefault(ex, sUp, 'left', true, 'lbl', '[cmd_dir == 1]');
addDefault(ex, sDn, 'left', true, 'lbl', '[cmd_dir == 2]');
addDefault(ex, sLt, 'left', true, 'lbl', '[cmd_dir == 3]');
addDefault(ex, sRt, 'left', true, 'lbl', '[cmd_dir == 4]');

% ---------- Phase 1 transitions -------------------------------------------
addT(awaitCode, gs, L('[start_btn && keypad_code == CORRECT_CODE]', '{send(EV_MAZE_UNLOCKED);}'), ...
     'src', 6, 'dst', 11, 'lbl', [840 205], 'order', 1);
addT(awaitCode, denied, L('[start_btn && keypad_code ~= CORRECT_CODE]', '{send(EV_CODE_INVALID);}'), ...
     'src', 2, 'dst', 10, 'lbl', [945 115], 'order', 2);
addT(denied, awaitCode, '[~start_btn]', 'src', 8, 'dst', 4, 'lbl', [1030 192]);

% ---------- Phase 2: command execution + bio-auth gating ------------------
addT(idle, ex, '[cmd_dir >= 1 && cmd_dir <= 4 && in(Bio_Auth.Orb_Monitor.Orb_Active)]', ...
     'src', 2, 'dst', 10, 'lbl', [1300 318], 'order', 1);
addT(idle, rej, L('[cmd_dir >= 1 && ~in(Bio_Auth.Orb_Monitor.Orb_Active)]', '{send(EV_CMD_REJECTED);}'), ...
     'src', 10, 'dst', 2, 'lbl', [880 318], 'order', 2);
addT(rej, idle, '[cmd_dir == 0]', 'src', 4, 'dst', 8, 'lbl', [985 410]);
% Lock-out: no cmd_dir arrow leaves Executing_Step -> presses ignored mid-step
addT(ex, wvv, L('after(1, sec)', '{send(EV_STEP_DONE);}'), 'src', 8, 'dst', 3, 'lbl', [1370 565]);

% ---------- Phase 3: vision verdict (broadcast from Region 3) -------------
addT(wvv,    idle,  'EV_SYNCED',     'src', 12, 'dst', 6, 'lbl', [1240 428]);
addT(wvv,    desyn, 'EV_DESYNC',     'src', 9,  'dst', 3, 'lbl', [985 530]);
addT(awaitV, mLost, 'EV_CAR_HIDDEN', 'src', 6,  'dst', 12,'lbl', [1240 550]);
addT(desyn,  idle,  'after(1, sec)', 'src', 1,  'dst', 7, 'lbl', [985 455]);

% ---------- Phase 4: endgame (needs limit switch AND camera) -------------
addT(amn,  eg,   'EV_ENDGAME',    'src', 6, 'dst', 12, 'lbl', [1275 662]);
addT(rel,  back, 'after(2, sec)', 'src', 3, 'dst', 9,  'lbl', [1090 748]);
addT(back, done, L('after(1, sec)', '{send(EV_GAME_COMPLETE);}'), 'src', 3, 'dst', 9, 'lbl', [1465 735]);

% ---------- Reset: ONE arrow from the Game_Session border -----------------
addT(gs, p1, L('[reset_btn]', '{send(EV_RESET);}'), 'src', 1, 'dst', 4, 'lbl', [1480 200]);

%% ========================================================================
%  REGION 3 : VISION POSITION VERIFICATION (AI)  (owns in_sync / at_end)
%  ========================================================================
r3 = mkState(ch, 'Vision_Verification', [20 410 640 450]);
r3.ExecutionOrder = 3;

vIdle = mkState(r3, 'Vision_Idle', [40 455 170 45]);
evalA = mkState(r3, L('Evaluating_ArUco', 'entry:', ...
    'in_sync = cam_row == virt_row && cam_col == virt_col;', ...
    'at_end = cam_row == END_ROW && cam_col == END_COL;', ...
    'at_end = at_end && limit_switch;'), [40 540 320 230]);

verd  = mkState(r3, 'Verdict', [450 445 195 400]);
vHid  = mkState(verd, L('Car_Hidden',        'entry: send(EV_CAR_HIDDEN);'), [465 490 165 60]);
vEnd  = mkState(verd, L('Endgame_Confirmed', 'entry: send(EV_ENDGAME);'),    [465 575 165 60]);
vDes  = mkState(verd, L('Position_Desync',   'entry: send(EV_DESYNC);'),     [465 660 165 60]);
vSyn  = mkState(verd, L('Position_Synced',   'entry: send(EV_SYNCED);'),     [465 745 165 60]);

addDefault(r3,   vIdle);
addDefault(verd, vSyn, 'x', 600);   % never used: verdicts are entered directly
addT(vIdle, evalA, 'EV_STEP_DONE', 'src', 6, 'dst', 11, 'lbl', [130 515]);
% Priority order = Phase 3 rules: hidden -> endgame -> desync -> synced
addT(evalA, vHid, '[~marker_visible]', 'src', 2,   'dst', 9, 'lbl', [365 528], 'order', 1);
addT(evalA, vEnd, '[at_end]',          'src', 2.6, 'dst', 9, 'lbl', [380 592], 'order', 2);
addT(evalA, vDes, '[~in_sync]',        'src', 3.4, 'dst', 9, 'lbl', [380 677], 'order', 3);
addT(evalA, vSyn, '[in_sync]',         'src', 4,   'dst', 9, 'lbl', [380 760], 'order', 4);
addT(vHid,  evalA, '[marker_visible]', 'src', 11,  'dst', 1, 'lbl', [365 470]);
addT(verd,  evalA, 'EV_STEP_DONE',     'src', 7,   'dst', 5, 'lbl', [330 810]);
addT(verd,  vIdle, 'EV_RESET',         'src', 11,  'dst', 3, 'lbl', [250 440]);

%% ========================================================================
%  REGION 4 : WEB UI / LCD DISPLAY (owns ui_msg)
%  ========================================================================
r4 = mkState(ch, 'UI_Display', [20 880 1830 330]);
r4.ExecutionOrder = 4;

kp     = mkState(r4, 'UI_Keypad_Screen', [40 925 420 255]);
uCode  = mkState(kp, L('UI_Enter_Code',    'entry: ui_msg = 0;'), [60 970 380 55]);
uDeny  = mkState(kp, L('UI_Access_Denied', 'entry: ui_msg = 1;'), [60 1090 380 60]);

gsc    = mkState(r4, 'UI_Game_Screens', [540 925 1300 270]);
ms     = mkState(gsc, 'UI_Maze_Screen', [560 960 935 225]);
aw     = mkState(ms, 'UI_Awaiting_Command', [580 995 530 180]);
uLoad  = mkState(aw, L('UI_Maze_Loaded', 'entry: ui_msg = 2;'), [705 1030 190 55]);
uSync  = mkState(aw, L('UI_Synced',      'entry: ui_msg = 3;'), [910 1030 190 55]);
uAuth  = mkState(aw, L('UI_Auth_Failed', 'entry: ui_msg = 4;'), [705 1110 190 55]);
uDes   = mkState(aw, L('UI_Desync',      'entry: ui_msg = 5;'), [910 1110 190 55]);
chk    = mkState(ms, 'UI_Checking', [1200 995 280 180]);
uVer   = mkState(chk, L('UI_Verifying_Step',  'entry: ui_msg = 6;'), [1215 1030 250 55]);
uHid   = mkState(chk, L('UI_Car_Not_Visible', 'entry: ui_msg = 7;'), [1215 1110 250 55]);
ue     = mkState(gsc, 'UI_Endgame', [1530 960 290 225]);
uRel   = mkState(ue, L('UI_Reward_Releasing', 'entry: ui_msg = 8;'), [1550 1000 250 55]);
uWin   = mkState(ue, L('UI_Victory',          'entry: ui_msg = 9;'), [1550 1105 250 60]);

addDefault(r4,  kp);
addDefault(kp,  uCode);
addDefault(gsc, ms);
addDefault(ms,  aw);
addDefault(aw,  uLoad);
addDefault(chk, uVer);
addDefault(ue,  uRel);

addT(uCode, uDeny, 'EV_CODE_INVALID',  'src', 6, 'dst', 12, 'lbl', [260 1050]);
addT(kp,    gsc,   'EV_MAZE_UNLOCKED', 'src', 2, 'dst', 10, 'lbl', [440 955]);
addT(gsc,   kp,    'EV_RESET',         'src', 8, 'dst', 4,  'lbl', [470 1140]);
% Inner transition (border of UI_Awaiting_Command -> child): one arrow
% instead of one per substate
addInner(aw, uAuth, 'EV_CMD_REJECTED', {uLoad, uSync, uDes}, [590 1095]);
addT(aw,  chk,  'EV_STEP_DONE',  'src', 2,   'dst', 10, 'lbl', [1115 975]);
addT(chk, uSync,'EV_SYNCED',     'src', 9.5, 'dst', 3,  'lbl', [1120 1040]);
addT(chk, uDes, 'EV_DESYNC',     'src', 8,   'dst', 3,  'lbl', [1120 1120]);
addT(uVer,uHid, 'EV_CAR_HIDDEN', 'src', 6,   'dst', 12, 'lbl', [1350 1088]);
addT(ms,  ue,   'EV_ENDGAME',    'src', 3,   'dst', 9,  'lbl', [1470 943]);
addT(uRel,uWin, 'EV_GAME_COMPLETE','src', 6, 'dst', 12, 'lbl', [1680 1072]);

%% ------------------------------------------------------------------------
%  LEGEND (annotation)
%  ------------------------------------------------------------------------
lg = Stateflow.Annotation(ch);
lg.Text = L('LEGEND - Team 49 Logic Grid Car', ...
    '', ...
    'cmd_dir / motor_cmd: 0 STOP, 1 UP, 2 DOWN, 3 LEFT, 4 RIGHT, 5 REVERSE', ...
    'rgb_color: 1 RED (no hand), 2 GREEN (hand on orb), 3 BLUE (won)', ...
    'ui_msg:', ...
    '  0 keypad + START only', ...
    '  1 "CODE INVALID: ACCESS DENIED."', ...
    '  2 maze + car icon + arrows shown', ...
    '  3 "SYNCED"', ...
    '  4 "AUTHENTICATION FAILED: PLACE HAND ON ORB TO ACTIVATE."', ...
    '  5 "DESYNC DETECTED" (icon snapped, 1 s pause)', ...
    '  6 step running / camera checking', ...
    '  7 "car NOT VISIBLE" (movement paused)', ...
    '  8 releasing reward (magnet off, servo 90 deg 2 s)', ...
    '  9 "You have successfully completed the maze!"', ...
    '', ...
    'Each output is written by ONE region only:', ...
    '  Bio_Auth -> rgb_color, buzzer_on', ...
    '  Game_Controller -> motor_cmd, electromagnet, servo_angle, virt_row/col', ...
    '  Vision_Verification -> in_sync, at_end (local)', ...
    '  UI_Display -> ui_msg');
lg.Position = [1880 20 420 330];

%% ------------------------------------------------------------------------
%  SIMULINK TEST HARNESS: Constant inputs (editable while running) + Displays
%  ------------------------------------------------------------------------
chartPath = ch.Path;
set_param(chartPath, 'Position', [420 40 720 620]);

inNames  = {'keypad_code','start_btn','orb_sensor','cmd_dir','limit_switch', ...
            'reset_btn','marker_visible','cam_row','cam_col'};
inTypes  = {'uint16','boolean','boolean','uint8','boolean', ...
            'boolean','boolean','uint8','uint8'};
inValues = {'4915','0','0','0','0','0','1','0','0'};
for k = 1:numel(inNames)
    blk = [modelName '/' inNames{k}];
    add_block('simulink/Sources/Constant', blk, ...
        'Value', inValues{k}, 'OutDataTypeStr', inTypes{k}, ...
        'Position', [180 40+62*k 280 70+62*k]);
    add_line(modelName, [inNames{k} '/1'], sprintf('%s/%d', ch.Name, k), 'autorouting', 'on');
end

outNames = {'motor_cmd','rgb_color','buzzer_on','electromagnet', ...
            'servo_angle','virt_row','virt_col','ui_msg'};
for k = 1:numel(outNames)
    blk = [modelName '/' outNames{k} '_disp'];
    add_block('simulink/Sinks/Display', blk, ...
        'Position', [860 40+66*k 960 72+66*k]);
    add_line(modelName, sprintf('%s/%d', ch.Name, k), [outNames{k} '_disp/1'], 'autorouting', 'on');
end

set_param(modelName, 'SolverType', 'Fixed-step', 'Solver', 'FixedStepDiscrete', ...
    'FixedStep', '0.05', 'StopTime', 'inf');
try set_param(modelName, 'EnablePacing', 'on', 'PacingRate', 1); catch, end

%% ------------------------------------------------------------------------
%  SAVE
%  ------------------------------------------------------------------------
save_system(modelName, outFile);
open_system(modelName);
ch.view;
fprintf('SUCCESS: generated %s\n', outFile);

%% ========================================================================
%  LOCAL HELPER FUNCTIONS
%  ========================================================================
function s = L(varargin)
    % Join lines into one multi-line Stateflow label
    s = strjoin(varargin, newline);
end

function s = mkState(parent, label, pos)
    s = Stateflow.State(parent);
    s.Position    = pos;
    s.LabelString = label;
end

function d = addData(chart, name, scope, type)
    d = Stateflow.Data(chart);
    d.Name     = name;
    d.Scope    = scope;
    d.DataType = type;
end

function d = addConst(chart, name, type, value)
    d = Stateflow.Data(chart);
    d.Name     = name;
    d.Scope    = 'Constant';
    d.DataType = type;
    d.Props.InitialValue = value;
end

function trySet(obj, prop, val)
    try obj.(prop) = val; catch, end
end

function o = parseOpts(defaults, args)
    o = defaults;
    for k = 1:2:numel(args), o.(args{k}) = args{k+1}; end
end

function t = addDefault(parent, dst, varargin)
    o = parseOpts(struct('left', false, 'lbl', '', 'x', []), varargin);
    p = dst.Position;
    t = Stateflow.Transition(parent);
    t.Destination = dst;
    if o.left
        t.DestinationOClock = 9;
        t.SourceEndpoint = [p(1) - 85, p(2) + p(4)/2];
    else
        t.DestinationOClock = 12;
        x = p(1) + p(3)/2;
        if ~isempty(o.x), x = o.x; end
        t.SourceEndpoint = [x, p(2) - 18];
    end
    if ~isempty(o.lbl)
        t.LabelString = o.lbl;
        if o.left, setLabelXY(t, [p(1) - 82, p(2) + p(4)/2 - 16]); end
    end
end

function t = addT(src, dst, label, varargin)
    o = parseOpts(struct('src', [], 'dst', [], 'lbl', [], 'order', []), varargin);
    t = Stateflow.Transition(commonParent(src, dst));
    t.Source      = src;
    t.Destination = dst;
    if ~isempty(o.src), t.SourceOClock      = o.src; end
    if ~isempty(o.dst), t.DestinationOClock = o.dst; end
    t.LabelString = label;
    if ~isempty(o.lbl),   setLabelXY(t, o.lbl); end
    if ~isempty(o.order), trySet(t, 'ExecutionOrder', o.order); end
end

function addInner(super, child, label, siblings, lblXY)
    % Inner transition from the superstate border to one of its children.
    % Fallback: one ordinary arrow from every sibling (same behaviour).
    try
        t = Stateflow.Transition(super);
        t.Source = super;
        t.Destination = child;
        t.SourceOClock = 9;
        t.DestinationOClock = 9;
        t.LabelString = label;
        setLabelXY(t, lblXY);
    catch
        if exist('t', 'var') && isvalid(t), delete(t); end
        for k = 1:numel(siblings)
            addT(siblings{k}, child, label);
        end
    end
end

function setLabelXY(t, xy)
    try
        p = t.LabelPosition;
        p(1:2) = xy;
        t.LabelPosition = p;
    catch
    end
end

function p = commonParent(a, b)
    % Lowest common ancestor = the correct owner of a transition
    if isAncestor(a, b), p = a; return; end          % inner transition
    ancA = ancestors(a);
    ancB = ancestors(b);
    for i = 1:numel(ancA)
        for j = 1:numel(ancB)
            if ancA{i}.Id == ancB{j}.Id, p = ancA{i}; return; end
        end
    end
    p = a.Chart;
end

function tf = isAncestor(a, b)
    tf = false;
    anc = ancestors(b);
    for i = 1:numel(anc)
        if anc{i}.Id == a.Id, tf = true; return; end
    end
end

function list = ancestors(x)
    list = {};
    p = x.getParent;
    while true
        list{end+1} = p; %#ok<AGROW>
        if isa(p, 'Stateflow.Chart'), break; end
        p = p.getParent;
    end
end
