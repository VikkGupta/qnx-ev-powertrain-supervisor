function report = replay_target_trace(resultsDir, reportPath)
% Optional differential replay using the frozen MATLAB v0.4 RHS, not the C RHS.
% Run in MATLAB after Python trace verification. This adapter has not been run
% in the authoring environment (MATLAB/Octave unavailable). No Simulink needed.
% It checks one-step equivalence and accumulates a free MATLAB trajectory.
if nargin < 2, reportPath = fullfile(resultsDir,'mil_replay_report.json'); end
addpath(fullfile(fileparts(mfilename('fullpath')),'reference'));
P = evg_hv_parameters_v04();
files = dir(fullfile(resultsDir,'*_steps.csv'));
assert(~isempty(files),'No step traces');
preNames = arrayfun(@(k)sprintf('pre%d',k),0:7,'UniformOutput',false);
postNames = arrayfun(@(k)sprintf('post%d',k),0:7,'UniformOutput',false);
dNames = arrayfun(@(k)sprintf('d%d',k),0:31,'UniformOutput',false);
report = struct('scope','MATLAB reference replay; not physical model validation','runs',[],'rows',0,'failures',0,'successfulRows',0,'maxStateAbs',0,'maxDiagAbs',0,'maxTrajectoryAbs',0);
for f = 1:numel(files)
    prefix = extractBefore(string(files(f).name),strlength(files(f).name)-strlength('_steps.csv')+1);
    M = readtable(fullfile(resultsDir,prefix+'_meta.csv'),'TextType','string');
    T = readtable(fullfile(resultsDir,files(f).name));
    sc = string(M.scenario(1));
    xref = P.initialState(:);
    switch sc
        case 'low_speed', xref(1)=0.5001;
        case 'overspeed', xref(1)=65;
        case 'plant_soc_dis', xref(7)=0.105;
        case 'plant_soc_chg', xref(7)=0.949;
        case 'plant_temp_derate', xref(8)=59;
        case 'plant_hot', xref(8)=60;
    end
    bad = double(height(T)~=M.attempts(1)); nvalid=0; peaks=[0,0,0];
    for i=1:height(T)
        pre=T{i,preNames}.'; post=T{i,postNames}.'; actual=T{i,dNames}.';
        u=T{i,{'plant_f','plant_r','steer','mu','grade'}}.';
        p=P.codegenVector(:); p(1)=T.mass(i); status=T.status(i);
        if sc=="invalid_state" && status==4, xref(2)=NaN; end
        bad=bad+double(~eqvec(xref,pre,1e-8,1e-8));
        [dx,d]=evg_plant_rhs_v04(pre,u,p);
        if status==0 || status==7
            if d(31)~=0 || any(~isfinite(dx)) || any(~isfinite(d)), bad=bad+1; break; end
            cand=pre+P.Ts*dx;
            [valid,~]=evg_validate_state_v04(cand,p);
            % Native code marks the candidate domain exit after computing RHS.
            if status==7, d(31)=1; end
            peaks(2)=max(peaks(2),max(abs(actual-d)));
            bad=bad+double(~eqvec(actual,d,1e-6,1e-8));
            bad=bad+double(any(actual([26:28 31])~=d([26:28 31])));
            if status==0
                nvalid=nvalid+1; bad=bad+double(~valid);
                peaks(1)=max(peaks(1),max(abs(post-cand)));
                bad=bad+double(~eqvec(post,cand,1e-8,1e-8));
                [dxFree,dFree]=evg_plant_rhs_v04(xref,u,p);
                if dFree(31)~=0, bad=bad+1; break; end
                xref=xref+P.Ts*dxFree;
                peaks(3)=max(peaks(3),max(abs(post-xref)));
                bad=bad+double(~eqvec(post,xref,1e-8,1e-8));
            else
                bad=bad+double(valid || ~isequaln(pre,post) || i~=height(T));
            end
        elseif any(status==[3 4 5])
            bad=bad+double(d(31)~=1 || ~isequaln(pre,post) || i~=height(T));
        else
            bad=bad+1; % No expected 1/2/6 in this target campaign.
        end
    end
    entry=struct('prefix',char(prefix),'rows',height(T),'successfulRows',nvalid,'failures',bad,'maxStateAbs',peaks(1),'maxDiagAbs',peaks(2),'maxTrajectoryAbs',peaks(3));
    if isempty(report.runs), report.runs=entry; else, report.runs(end+1)=entry; end
    report.rows=report.rows+height(T);report.successfulRows=report.successfulRows+nvalid;report.failures=report.failures+bad;
    report.maxStateAbs=max(report.maxStateAbs,peaks(1));report.maxDiagAbs=max(report.maxDiagAbs,peaks(2));report.maxTrajectoryAbs=max(report.maxTrajectoryAbs,peaks(3));
    fprintf('%s: rows=%d, successful=%d, failures=%d\n',prefix,height(T),nvalid,bad);
end
report.pass=report.failures==0 && report.successfulRows>0;
fid=fopen(reportPath,'w');assert(fid>=0,'Cannot open report');cleanup=onCleanup(@()fclose(fid));
fprintf(fid,'%s\n',jsonencode(report));
assert(report.pass,'Differential replay failed or has no successful samples');
end
function ok=eqvec(a,b,absTol,relTol)
ok=all((isfinite(a)&isfinite(b)&(abs(a-b)<=absTol+relTol*max(abs(a),abs(b))) | (isnan(a)&isnan(b)) | (isinf(a)&isinf(b)&a==b));
end
