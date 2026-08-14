%%this MATLAB Script will read and graph the data outputted by analog_pulse_log_and_count.exe

samplesper = 200000 * 5 * 3; %%frequency * seconds per recording * recordings per file
filestoread = 4; %%number of "record" files

table = readtable("pulses.csv");
max = table.max;
samplenum = table.samplenumber;

n = 1;
while n <= filestoread
    if n <= 9 
        filename = "record0" + n + ".csv";
    else
        filename = "record"  + n + ".csv";
    end
    data = readmatrix(filename);
    t = 1:1:size(data);
    t = t + (n-1)*samplesper;
    %s = size(data);
    %t = linspace(0, (s(1,1)/50000), s(1,1)).';
    
    samplemini = samplenum(samplenum > (n-1)*samplesper & samplenum <= n*samplesper);
    maxmini = max(samplenum > (n-1)*samplesper & samplenum <= n*samplesper);

    figure(n);
    plot(t, data);
    title(filename);
    hold on;
    scatter(samplemini, maxmini, 'r');
    hold off;
    n = n + 1;
end
