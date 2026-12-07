// Writes the impulse response of JUCE's Oversampling (up + down, no processing in between)
// for every factor / filter type / quality / integer-latency combination, so the delay
// curve of a reference plugin's bypass path can be matched to one of them.
#include <juce_dsp/juce_dsp.h>
#include <fstream>
#include <iostream>

int main (int argc, char** argv)
{
    const juce::String outDir = argc > 1 ? argv[1] : ".";
    using OS = juce::dsp::Oversampling<double>;
    const int block = 512, total = 16384;
    for (int stages = 1; stages <= 4; ++stages)
        for (auto type : { OS::filterHalfBandPolyphaseIIR, OS::filterHalfBandFIREquiripple })
            for (bool maxQ : { true, false })
                for (bool intLat : { false, true })
                {
                    OS os (1, (size_t) stages, type, maxQ, intLat);
                    os.initProcessing ((size_t) block);
                    std::vector<double> ir ((size_t) total, 0.0), buf ((size_t) block), upIr;
                    for (int start = 0; start < total; start += block)
                    {
                        std::fill (buf.begin(), buf.end(), 0.0);
                        if (start == 0)
                            buf[0] = 1.0;
                        double* chans[] = { buf.data() };
                        juce::dsp::AudioBlock<double> b (chans, 1, (size_t) block);
                        auto up = os.processSamplesUp (b);
                        // the up-sampled stream alone (factor x longer), for true-peak detectors
                        const auto* u = up.getChannelPointer (0);
                        upIr.insert (upIr.end(), u, u + up.getNumSamples());
                        os.processSamplesDown (b);
                        std::copy (buf.begin(), buf.end(), ir.begin() + start);
                    }
                    const auto name = juce::String::formatted ("%dx_%s_%s_%s", 1 << stages,
                        type == OS::filterHalfBandPolyphaseIIR ? "iir" : "fir", maxQ ? "maxq" : "std", intLat ? "intlat" : "frac");
                    std::ofstream f ((outDir + "/" + name + ".f64").toStdString(), std::ios::binary);
                    f.write (reinterpret_cast<const char*> (ir.data()), (std::streamsize) (ir.size() * sizeof (double)));
                    std::ofstream fu ((outDir + "/" + name + "_up.f64").toStdString(), std::ios::binary);
                    fu.write (reinterpret_cast<const char*> (upIr.data()), (std::streamsize) (upIr.size() * sizeof (double)));
                    std::cout << name << " latency " << os.getLatencyInSamples() << "\n";
                }
    return 0;
}
