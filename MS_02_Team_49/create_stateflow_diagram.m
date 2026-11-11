%% ========================================================================
%  CSEN701 - Embedded Systems Architecture | Milestone 2 (MS_02)
%  Team 49 - Project 3: Logic Grid Car
%  Automated MATLAB Stateflow Generator -> MS_02_Team_49_Diagram.slx
%  ========================================================================
%  HOW TO USE:
%    1. Open MATLAB (or MATLAB Online at https://matlab.mathworks.com)
%    2. Open this file (create_stateflow_diagram.m) and click "Run"
%    3. It will automatically generate, open, and save:
%         - MS_02_Team_49_Diagram.slx
%         - MS_02_Team_t_Diagram.slx
%
%  REQUIRED CONCEPTS DEMONSTRATED:
%    1. Concurrency   : 4 Parallel (AND) Regions executing simultaneously
%    2. Orthogonality : Independent subsystems (Bio-Auth, Mobility, Vision, Display)
%    3. Broadcasting  : Local events (EV_AUTH_LOST, EV_STEP_DONE, EV_DESYNC,
%                       EV_SYNCED, EV_ENDGAME, EV_RESET) broadcast across regions
%    4. Hierarchy     : Superstates (Active_Gameplay, Endgame_Reward) grouping
%                       substates with shared high-level transitions
%  ========================================================================

clear; clc;
bdclose('all');

modelName = 'MS_02_Team_49_Diagram';
if exist([modelName '.slx'], 'file')
    delete([modelName '.slx']);
end

% Create new Simulink model with a Stateflow Chart
sfnew(modelName);
rt = sfroot;
m  = rt.find('-isa', 'Simulink.BlockDiagram', 'Name', modelName);
ch = m.find('-isa', 'Stateflow.Chart');
ch.Name = 'Logic_Grid_Car_Stateflow';
ch.ActionLanguage = 'C';

% Set top-level chart decomposition to PARALLEL (AND) for Concurrency & Orthogonality
ch.Decomposition = 'PARALLEL_AND';

%% ========================================================================
%  1. DEFINE INPUTS, OUTPUTS, AND BROADCAST EVENTS
%  ========================================================================
addData = @(name, scope, type) createData(ch, name, scope, type);

% Sensor & UI Inputs
addData('keypad_code',    'Input',  'uint16');
addData('start_btn',      'Input',  'boolean');
addData('orb_sensor',     'Input',  'boolean');
addData('cmd_dir',        'Input',  'uint8');
addData('limit_switch',   'Input',  'boolean');
addData('reset_btn',      'Input',  'boolean');
addData('marker_visible', 'Input',  'boolean');
addData('camera_cell',    'Input',  'uint8');

% Actuator & UI Outputs
addData('virtual_cell',   'Output', 'uint8');
addData('motor_state',    'Output', 'uint8');
addData('rgb_color',      'Output', 'uint8');
addData('buzzer_on',      'Output', 'boolean');
addData('electromagnet',  'Output', 'boolean');
addData('servo_angle',    'Output', 'uint8');
addData('lcd_status',     'Output', 'uint8');

% Local Broadcast Events (Demonstrates BROADCASTING between Orthogonal Regions)
evNames = {'EV_MAZE_UNLOCKED', 'EV_AUTH_OK', 'EV_AUTH_LOST', ...
           'EV_STEP_DONE', 'EV_SYNCED', 'EV_DESYNC', ...
           'EV_CAR_HIDDEN', 'EV_ENDGAME', 'EV_RESET'};
for i = 1:numel(evNames)
    ev = Stateflow.Event(ch);
    ev.Name  = evNames{i};
    ev.Scope = 'Local';
end

%% ========================================================================
%  REGION 1: BIO-AUTHENTICATION GATING (Orthogonal Parallel AND State 1)
%  ========================================================================
r1 = Stateflow.State(ch);
r1.Name = 'Bio_Auth_Gating';
r1.Position = [40, 40, 520, 260];
r1.Decomposition = 'EXCLUSIVE_OR';
r1.ExecutionOrder = 1;

s_orb_inactive = Stateflow.State(r1);
s_orb_inactive.Position = [70, 90, 210, 180];
s_orb_inactive.LabelString = sprintf(['Orb_Inactive\n' ...
    'entry: rgb_color = 1;\n' ...
    'send(EV_AUTH_LOST);']);

% Hierarchy inside Orb_Inactive: 3-second Warning Buzzer -> Silent
s_buz_warn = Stateflow.State(s_orb_inactive);
s_buz_warn.Position = [85, 145, 180, 50];
s_buz_warn.LabelString = sprintf('Buzzer_Warning_3s\nentry: buzzer_on = 1;');

s_buz_off = Stateflow.State(s_orb_inactive);
s_buz_off.Position = [85, 210, 180, 45];
s_buz_off.LabelString = sprintf('Buzzer_Silent\nentry: buzzer_on = 0;');

addDefaultTransition(s_orb_inactive, s_buz_warn);
addTransition(s_buz_warn, s_buz_off, 'after(3, sec)');

s_orb_active = Stateflow.State(r1);
s_orb_active.Position = [330, 110, 200, 120];
s_orb_active.LabelString = sprintf(['Orb_Active\n' ...
    'entry: rgb_color = 2;\n' ...
    'buzzer_on = 0;\n' ...
    'send(EV_AUTH_OK);']);

addDefaultTransition(r1, s_orb_inactive);
addTransition(s_orb_inactive, s_orb_active, '[orb_sensor == 1]');
addTransition(s_orb_active, s_orb_inactive, '[orb_sensor == 0]');

%% ========================================================================
%  REGION 2: MAZE & MOBILITY CONTROLLER (Orthogonal Parallel AND State 2)
%  ========================================================================
r2 = Stateflow.State(ch);
r2.Name = 'Maze_And_Mobility_Controller';
r2.Position = [600, 40, 780, 560];
r2.Decomposition = 'EXCLUSIVE_OR';
r2.ExecutionOrder = 2;

% Phase 1: Keypad Lock
s_phase1 = Stateflow.State(r2);
s_phase1.Position = [630, 90, 220, 110];
s_phase1.LabelString = sprintf(['Phase1_Keypad_Lock\n' ...
    'entry: motor_state = 0;\n' ...
    'electromagnet = 1;\n' ...
    'servo_angle = 0;\n' ...
    'virtual_cell = 0;']);

% Superstate 1 (Hierarchy): Active_Gameplay (Phases 2 & 3)
s_gameplay = Stateflow.State(r2);
s_gameplay.Position = [630, 230, 720, 190];
s_gameplay.LabelString = 'Active_Gameplay';
s_gameplay.Decomposition = 'EXCLUSIVE_OR';

s_idle = Stateflow.State(s_gameplay);
s_idle.Position = [650, 275, 150, 110];
s_idle.LabelString = sprintf('Idle_Ready\nentry: motor_state = 0;');

s_step = Stateflow.State(s_gameplay);
s_step.Position = [835, 275, 165, 110];
s_step.LabelString = sprintf(['Executing_Step\n' ...
    'entry: motor_state = cmd_dir;\n' ...
    'virtual_cell = virtual_cell + 1;']);

s_wait_vis = Stateflow.State(s_gameplay);
s_wait_vis.Position = [1030, 275, 145, 110];
s_wait_vis.LabelString = sprintf('Wait_Vision_Verify\nentry: motor_state = 0;');

s_desync = Stateflow.State(s_gameplay);
s_desync.Position = [1200, 275, 135, 110];
s_desync.LabelString = sprintf(['Desync_Recovery\n' ...
    'entry: virtual_cell = camera_cell;\n' ...
    'motor_state = 0;']);

addDefaultTransition(s_gameplay, s_idle);
addTransition(s_idle, s_step, '[cmd_dir > 0 && in(Bio_Auth_Gating.Orb_Active)]');
addTransition(s_step, s_wait_vis, 'after(1, sec){send(EV_STEP_DONE);}');
addTransition(s_wait_vis, s_idle, 'EV_SYNCED');
addTransition(s_wait_vis, s_desync, 'EV_DESYNC');
addTransition(s_desync, s_idle, 'after(1, sec)');

% Superstate 2 (Hierarchy): Phase4_Endgame_Reward
s_endgame = Stateflow.State(r2);
s_endgame.Position = [630, 450, 720, 130];
s_endgame.LabelString = 'Phase4_Endgame_Reward';
s_endgame.Decomposition = 'EXCLUSIVE_OR';

s_drop = Stateflow.State(s_endgame);
s_drop.Position = [655, 485, 200, 80];
s_drop.LabelString = sprintf(['Release_Reward\n' ...
    'entry: motor_state = 0;\n' ...
    'rgb_color = 3;\n' ...
    'electromagnet = 0;\n' ...
    'servo_angle = 90;']);

s_back = Stateflow.State(s_endgame);
s_back.Position = [890, 485, 200, 80];
s_back.LabelString = sprintf(['Step_Back_Reveal\n' ...
    'entry: motor_state = 2;\n' ...
    'servo_angle = 0;']);

s_win = Stateflow.State(s_endgame);
s_win.Position = [1125, 485, 200, 80];
s_win.LabelString = sprintf('Maze_Completed\nentry: motor_state = 0;');

addDefaultTransition(s_endgame, s_drop);
addTransition(s_drop, s_back, 'after(2, sec)');
addTransition(s_back, s_win, 'after(1, sec)');

% High-level Transitions in Region 2
addDefaultTransition(r2, s_phase1);
addTransition(s_phase1, s_gameplay, '[start_btn == 1 && keypad_code == 4915]{send(EV_MAZE_UNLOCKED);}');
addTransition(s_gameplay, s_endgame, 'EV_ENDGAME');
addTransition(s_gameplay, s_phase1, '[reset_btn == 1]{send(EV_RESET);}');
addTransition(s_endgame, s_phase1, '[reset_btn == 1]{send(EV_RESET);}');

%% ========================================================================
%  REGION 3: VISION POSITION VERIFICATION (AI) (Parallel AND State 3)
%  ========================================================================
r3 = Stateflow.State(ch);
r3.Name = 'Vision_Position_Verification_AI';
r3.Position = [40, 330, 520, 270];
r3.Decomposition = 'EXCLUSIVE_OR';
r3.ExecutionOrder = 3;

s_vis_idle = Stateflow.State(r3);
s_vis_idle.Position = [65, 380, 150, 80];
s_vis_idle.LabelString = 'Vision_Idle';

s_vis_check = Stateflow.State(r3);
s_vis_check.Position = [250, 370, 280, 100];
s_vis_check.LabelString = 'Evaluate_ArUco_Marker';

s_vis_hidden = Stateflow.State(r3);
s_vis_hidden.Position = [250, 500, 280, 80];
s_vis_hidden.LabelString = sprintf(['Marker_Lost_Pause\n' ...
    'entry: send(EV_CAR_HIDDEN);']);

addDefaultTransition(r3, s_vis_idle);
addTransition(s_vis_idle, s_vis_check, 'EV_STEP_DONE');
addTransition(s_vis_check, s_vis_hidden, '[marker_visible == 0]');
addTransition(s_vis_hidden, s_vis_check, '[marker_visible == 1]');
addTransition(s_vis_check, s_vis_idle, '[marker_visible == 1 && limit_switch == 1]{send(EV_ENDGAME);}');
addTransition(s_vis_check, s_vis_idle, '[marker_visible == 1 && limit_switch == 0 && camera_cell == virtual_cell]{send(EV_SYNCED);}');
addTransition(s_vis_check, s_vis_idle, '[marker_visible == 1 && camera_cell ~= virtual_cell]{send(EV_DESYNC);}');

%% ========================================================================
%  REGION 4: LCD & WEB UI DISPLAY MANAGER (Parallel AND State 4)
%  ========================================================================
r4 = Stateflow.State(ch);
r4.Name = 'Display_And_UI_Feedback';
r4.Position = [40, 620, 1340, 150];
r4.Decomposition = 'EXCLUSIVE_OR';
r4.ExecutionOrder = 4;

s_ui_lock = Stateflow.State(r4);
s_ui_lock.Position = [70, 660, 200, 85];
s_ui_lock.LabelString = sprintf('UI_Keypad_Locked\nentry: lcd_status = 0;');

s_ui_sync = Stateflow.State(r4);
s_ui_sync.Position = [330, 660, 200, 85];
s_ui_sync.LabelString = sprintf('UI_Synced_Ready\nentry: lcd_status = 1;');

s_ui_desync = Stateflow.State(r4);
s_ui_desync.Position = [590, 660, 200, 85];
s_ui_desync.LabelString = sprintf('UI_Desync_Alert\nentry: lcd_status = 2;');

s_ui_auth_err = Stateflow.State(r4);
s_ui_auth_err.Position = [850, 660, 200, 85];
s_ui_auth_err.LabelString = sprintf('UI_Auth_Lost_Alert\nentry: lcd_status = 3;');

s_ui_win = Stateflow.State(r4);
s_ui_win.Position = [1110, 660, 230, 85];
s_ui_win.LabelString = sprintf('UI_Victory_Message\nentry: lcd_status = 4;');

addDefaultTransition(r4, s_ui_lock);
addTransition(s_ui_lock, s_ui_sync, 'EV_MAZE_UNLOCKED');
addTransition(s_ui_sync, s_ui_desync, 'EV_DESYNC');
addTransition(s_ui_desync, s_ui_sync, 'EV_SYNCED');
addTransition(s_ui_sync, s_ui_auth_err, 'EV_AUTH_LOST');
addTransition(s_ui_auth_err, s_ui_sync, 'EV_AUTH_OK');
addTransition(s_ui_sync, s_ui_win, 'EV_ENDGAME');
addTransition(s_ui_win, s_ui_lock, 'EV_RESET');

%% ========================================================================
%  SAVE BOTH NAMING CONVENTIONS (.slx)
%  ========================================================================
save_system(modelName, [modelName '.slx']);
copyfile([modelName '.slx'], 'MS_02_Team_t_Diagram.slx');
disp('SUCCESS: Generated MS_02_Team_49_Diagram.slx and MS_02_Team_t_Diagram.slx!');

%% ========================================================================
%  LOCAL HELPER FUNCTIONS
%  ========================================================================
function d = createData(chart, name, scope, type)
    d = Stateflow.Data(chart);
    d.Name = name;
    d.Scope = scope;
    d.DataType = type;
end

function t = addDefaultTransition(parentState, destState)
    t = Stateflow.Transition(parentState);
    t.Destination = destState;
    t.DestinationOClock = 12;
    t.SourceEndpoint = [destState.Position(1) + destState.Position(3)/2, destState.Position(2) - 18];
end

function t = addTransition(srcState, destState, labelStr)
    t = Stateflow.Transition(srcState.Chart);
    t.Source = srcState;
    t.Destination = destState;
    t.LabelString = labelStr;
end

