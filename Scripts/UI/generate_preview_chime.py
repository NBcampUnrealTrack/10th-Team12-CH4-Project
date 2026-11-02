"""Original short menu preview sound, synthesized without third-party audio assets."""
from pathlib import Path
import math,struct,wave
destination=Path(__file__).resolve().parents[2]/'Content/Chanho/UI/Audio/Source/S_UI_Preview.wav'
destination.parent.mkdir(parents=True,exist_ok=True)
rate=44100
samples=[]
for i in range(int(rate*.65)):
    t=i/rate
    sample=0
    for start,frequency in [(0,659.255),(.09,783.991),(.18,1046.502)]:
        dt=t-start
        if dt>=0:
            envelope=min(1,dt/.008)*math.exp(-dt*12)
            sample+=.12*envelope*(math.sin(2*math.pi*frequency*dt)+.18*math.sin(2*math.pi*frequency*2*dt))
    samples.append(struct.pack('<h',int(max(-1,min(1,sample))*32767)))
with wave.open(str(destination),'wb') as output:
    output.setparams((1,2,rate,len(samples),'NONE','not compressed'))
    output.writeframes(b''.join(samples))
print(destination)
