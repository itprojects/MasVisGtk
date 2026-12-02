/*
Copyright 2025-2026 ITProjects

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

MasVisGtkPluginAudioProcessor::MasVisGtkPluginAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
    )
#endif
{
    //debugging to file as DAW plugin
    //log_file.open("C:\\Users\\tester\\masvisgtk_log.txt", std::ios::out | std::ios::app | std::ios::binary);
    //log_file << "debug message" << std::endl;

    set_ap_freqs();//set default ap, prevents bug
}

MasVisGtkPluginAudioProcessor::~MasVisGtkPluginAudioProcessor()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool MasVisGtkPluginAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions,
    // will only load plugins that support stereo bus layouts.
    if
    (
        layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono() &&
        layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()
    )
        return false;

    // This checks if the input layout matches the output layout
#if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
#endif

    return true;
#endif
}
#endif

const juce::String MasVisGtkPluginAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool MasVisGtkPluginAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool MasVisGtkPluginAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool MasVisGtkPluginAudioProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double MasVisGtkPluginAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int MasVisGtkPluginAudioProcessor::getNumPrograms()
{
    return 1;
    // NB: some hosts don't cope very well if you tell them there are 0 programs,
    // so this should be at least 1, even if you're not really implementing programs.
}

int MasVisGtkPluginAudioProcessor::getCurrentProgram()
{
    return 0;
}

void MasVisGtkPluginAudioProcessor::setCurrentProgram(int index)
{
}

const juce::String MasVisGtkPluginAudioProcessor::getProgramName(int index)
{
    return {};
}

void MasVisGtkPluginAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
}

void MasVisGtkPluginAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    if (is_plugin_enabled)
    {
        channel_layout_description = getBusesLayout().getMainInputChannelSet().getDescription();

        processing_error = juce::String("");//reset errors
        fs = (float)sampleRate;
        do_init = true;//trigger init in processBlock()
        dr_blocks = (int)(3.0 * sampleRate);
        samples_per_block = samplesPerBlock;

        //true peak finding code, by oversampling, because the MasVis
        //desktop implementation uses the slow coefficients' method
        //VST code is based on ITU R-REC-BS.1770-4,
        //forum.juce.com/t/true-peak-measuring-is-it-really-that-simple/52601
        //4x oversampling for 48/44.1 kHz
        //2x pversampling for 96/88.2 kHz
        //no oversampling for   192.0 kHz
        double oversampling_factor = 1 / (sampleRate / 192000);
        if (oversampling_factor > 1) {
            oversampling_processor.reset
            (
                new juce::dsp::Oversampling<float>
                (
                    getTotalNumInputChannels(),//nc
                    static_cast<size_t>(std::log2(oversampling_factor)),//order
                    juce::dsp::Oversampling<float>::FilterType::filterHalfBandFIREquiripple
                )
            );
            oversampling_processor->initProcessing(samplesPerBlock);
            oversampling_processor->reset();

            true_peak_scratch_buffer.setSize(getTotalNumOutputChannels(), samplesPerBlock);
        } else oversampling_processor.reset();

        //integrated loudness analysis
        loudness_temporary_buffer.setSize(getTotalNumOutputChannels(), samplesPerBlock);
    }
}

void MasVisGtkPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{

    if (is_plugin_enabled)
    {
        auto totalNumInputChannels = getTotalNumInputChannels();
        auto totalNumOutputChannels = getTotalNumOutputChannels();

        if (do_init)
        {
            do_init = false;
            nc = totalNumInputChannels;//number of channels in audio
            total_samples = 0;
            clear();
            prepare_params();
        }

        for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
            buffer.clear(i, 0, buffer.getNumSamples());

        unsigned int n_samples = buffer.getNumSamples();

        if (nc < 3)
        {
            //integrated loudness analysis
            //wrappers, no data copied here
            juce::dsp::AudioBlock<float> input_block(buffer);
            juce::dsp::AudioBlock<float> output_block(loudness_temporary_buffer);

            //read from input_block, write to output_block, input remains the same
            juce::dsp::ProcessContextNonReplacing<float> context(input_block, output_block);
            loudness_filter.process(context);

            unsigned long current_sample = total_samples;
            std::vector<float>sq_sum_filtered_samples(nc, 0.0f);

            for (unsigned int i = 0; i < n_samples; ++i)
            {
                if (current_sample % ns_step == 0)
                    overlapping_regions.push_back({ 0, current_sample, current_sample + ns_gate, std::vector<float>(nc, 0.0f) });

                for (short m = 0; m < nc; ++m)
                    sq_sum_filtered_samples[m] = loudness_temporary_buffer.getSample(m, i) * loudness_temporary_buffer.getSample(m, i);

                for (size_t j = overlapping_regions.size() - 1; -1 != j; --j)
                {
                    if (current_sample >= overlapping_regions[j].start && current_sample < overlapping_regions[j].end)
                    {
                        ++overlapping_regions[j].n;
                        for (short m = 0; m < nc; ++m)
                            overlapping_regions[j].sq_sum_filtered_samples[m] += sq_sum_filtered_samples[m];
                    }
                    else break;//by definition, do not regress back outside overlaps
                }

                ++current_sample;
            }
        }

        //add total samples, before AP analysis
        total_samples += n_samples;//total_samples is per channel

        for (int channel = 0; channel < totalNumInputChannels; ++channel)
        {
            float last_sample = 0.0f;
            float previous_y_sample = 0.0f;
            float cache_sum_of_square_block = 0.0f;
            float cache_sum_of_squares_local = 0.0f;
            float cache_sum_of_squares_total = 0.0f;
            size_t clipped_count = 0;

            //create first rms and peak blocks on channel
            if (dr_channel_block_rms.at(channel).size() == 0)
            {
                dr_channel_block_rms.at(channel).push_back(0.0f);
                dr_channel_block_peaks.at(channel).push_back(0.0f);
            }

            for (int ith_freq = 0; ith_freq < len_ap_freq; ++ith_freq)
            {
                for (unsigned int nth_sample = 0; nth_sample < n_samples; ++nth_sample)
                {
                    float sample = buffer.getSample(channel, nth_sample);//new sample to process

                    if (nth_sample == 0)//restore cached values
                    {
                        last_sample = last_sample_caches.at(channel).at(ith_freq);
                        previous_y_sample = previous_y_sample_caches.at(channel).at(ith_freq);
                        cache_sum_of_squares_local = ap_rms.at(channel).at(ith_freq);
                        cache_sum_of_squares_total = total_peak_rms_cf.at(channel).at(1);
                    }

                    //calculate channel histogram, peak, rms, dr,
                    //only once, in the first processed frequency,
                    //calculation is the same for evey frequency
                    if (ith_freq == 0)
                    {
                        //block peak finding, dynaimc range
                        if (std::fabs(sample) > dr_channel_block_peaks.at(channel).back())
                            dr_channel_block_peaks.at(channel).back() = std::fabs(sample);

                        //total channel peak, crest factor
                        if (std::fabs(sample) > total_peak_rms_cf.at(channel).at(0))
                            total_peak_rms_cf.at(channel).at(0) = std::fabs(sample);

                        //rms, dynamic range
                        cache_sum_of_square_block = sample * sample;
                        dr_channel_block_rms.at(channel).back() += cache_sum_of_square_block;

                        //check if new rms block should be create, dynamic range
                        if ((total_samples - n_samples + (nth_sample + 1)) % dr_blocks == 0)
                        {
                            dr_channel_block_rms.at(channel).push_back(0);
                            dr_channel_block_peaks.at(channel).push_back(0.0f);

                            //marking tail samples index (last remaining)
                            dr_channel_block_tail_rms.at(channel) = current_samples.at(channel)[0] + 1;
                        }

                        //rms, crest factor
                        cache_sum_of_squares_total += cache_sum_of_square_block;

                        //histogram, expecting samples to be -1.0f to 1.0f, i.e. 0.5555f
                        int hist_value = std::lround(sample * 300);// or 100 for -100:100
                        if (hist_value <= -300)
                        {
                            histogram_bins[channel][-300] += 1;//left shoulder of histogram
                        }
                        else if (hist_value >= 300)
                        {
                            histogram_bins[channel][300] += 1;//right shoulder of histogram
                        }
                        else
                        {
                            histogram_bins[channel][hist_value] += 1;
                        }
                    }

                    float y_sample = 0.0f;//lfilter value of sample
                    if (current_samples.at(channel).at(ith_freq) >= 1)
                    {
                        y_sample = ap_ba.at(ith_freq)[0] * sample;
                        y_sample = y_sample + ap_ba.at(ith_freq)[1] * last_sample;
                        y_sample = y_sample - ap_ba.at(ith_freq)[3] * previous_y_sample;
                    }

                    //store processed local peak maxima
                    if (y_sample > ap_peak[channel][ith_freq])
                        ap_peak[channel][ith_freq] = y_sample;

                    last_sample = sample;
                    previous_y_sample = y_sample;

                    cache_sum_of_squares_local += y_sample * y_sample;

                    //check and count for clipping
                    if (std::abs(sample) >= 0.999f)
                        ++clipped_count;

                    //store values for next loop iteration
                    if (nth_sample + 1 == n_samples)
                    {
                        last_sample_caches.at(channel).at(ith_freq) = sample;
                        previous_y_sample_caches.at(channel).at(ith_freq) = y_sample;
                        ap_rms.at(channel).at(ith_freq) = cache_sum_of_squares_local;
                        total_peak_rms_cf.at(channel).at(1) = cache_sum_of_squares_total;
                    }

                    //keep count of processed samples
                    ++current_samples.at(channel).at(ith_freq);
                }
            }

            //aggregate clipped count per channel
            if (clipped_count > 0)
                clipped_samples[channel] += clipped_count;
        }

        //true peak oversampling method
        auto audioBlock = juce::dsp::AudioBlock<float>(buffer);
        if (oversampling_processor != nullptr)
        {
            //oversample the audio block, not changing the buffer
            //find_true_peaks(oversampling_processor->processSamplesUp(buffer));

            juce::dsp::AudioBlock<float> samples_up = oversampling_processor->processSamplesUp(buffer);
            find_true_peaks(samples_up);
        }
        else
        {
            //sample rate already 192kHz, get read loudest sample
            find_true_peaks(audioBlock);
        }
    }
}

void MasVisGtkPluginAudioProcessor::releaseResources()
{
    if (is_plugin_enabled) {
        try {
            if (dr_channel_block_rms.size() > 0)
            {
                if (dr_channel_block_rms[0].size() >= 3)//check 3 seconds minimum
                {
                    for (int channel = 0; channel < nc; ++channel)
                    {
                        // Is array non-zero valued
                        bool array_has_values = false;
                        for (int i = -300; i < 301; ++i)
                        {
                            if (histogram_bins[channel][i] > 0)
                            {
                                if (!array_has_values)
                                    array_has_values = true;

                                //find minimum and maximum (log2) per channel
                                if (histogram_bins[channel][i] < histogram_channel_minimums[channel])
                                    histogram_channel_minimums[channel] = histogram_bins[channel][i];//minimum

                                if (histogram_bins[channel][i] > histogram_channel_maximums[channel])
                                    histogram_channel_maximums[channel] = histogram_bins[channel][i];//maximum
                            }
                        }

                        if (array_has_values)
                        {
                            //histogram fitting parameters
                            float log10_min = 0.001f;
                            if (histogram_channel_minimums[channel] > 0)
                            {
                                log10_min = log10(histogram_channel_minimums[channel]);
                            }
                            float log10_max = log10(histogram_channel_maximums[channel]);
                            float param_log10 = log10_max - log10_min;
                            float px_min = 5;
                            //float px_max = y_offset;//304, range of 299 pixels
                            float param_px = y_offset - px_min;

                            for (int i = -300; i < 301; ++i)
                            {
                                if (histogram_bins[channel][i] > 0)
                                {
                                    float rescaled = param_px * ((log10(histogram_bins[channel][i]) - log10_min) / (param_log10));

                                    histogram_bins[channel][i] = -rescaled + y_offset;
                                }
                                else
                                {
                                    histogram_bins[channel][i] = y_offset;
                                }

                                //prepare histogram paths
                                if (i == -300)//renew path(s) at first index
                                {
                                    histogram_paths[channel].startNewSubPath
                                    (
                                        (float)(i + 300),
                                        y_offset
                                    );
                                }
                                else
                                {
                                    //add points to path
                                    histogram_paths[channel].lineTo
                                    (
                                        (float)(i + 300),
                                        histogram_bins[channel][i]
                                    );
                                }
                            }
                        }
                    }

                    for (int j = 0; j < len_ap_freq; ++j)
                    {
                        for (int i = 0; i < nc; ++i)
                        {
                            //final parameter calculations
                            ap_rms[i][j] = rms(ap_rms[i][j], total_samples);
                            ap_crest[i][j] = db(ap_peak[i][j], ap_rms[i][j]);

                            //prepare allpass crest factor paths
                            if (j == 0)//renew path(s) at first index
                            {
                                if (invert_cf_plot)
                                {
                                    allpass_crest_factor_paths[i].startNewSubPath(
                                        ap_freq_px_locations[j],
                                        std::roundf(y_offset_ap + (y_scale_ap * ap_crest[i][j]))
                                    );
                                }
                                else
                                {
                                    allpass_crest_factor_paths[i].startNewSubPath(
                                        ap_freq_px_locations[j],
                                        std::roundf(y_offset_ap - (y_scale_ap * ap_crest[i][j]))
                                    );
                                }
                            }
                            else
                            {
                                //add points to path
                                if (invert_cf_plot)
                                {
                                    allpass_crest_factor_paths[i].lineTo(
                                        ap_freq_px_locations[j],
                                        std::roundf(y_offset_ap + (y_scale_ap * ap_crest[i][j]))
                                    );
                                }
                                else
                                {
                                    allpass_crest_factor_paths[i].lineTo(
                                        ap_freq_px_locations[j],
                                        std::roundf(y_offset_ap - (y_scale_ap * ap_crest[i][j]))
                                    );
                                }
                            }
                        }
                    }

                    for (int channel = 0; channel < nc; ++channel)
                    {
                        total_peak_rms_cf[channel][1] = rms(total_peak_rms_cf[channel][1], total_samples);
                        total_peak_rms_cf[channel][2] = db(total_peak_rms_cf[channel][0], total_peak_rms_cf[channel][1]);

                        //make crest factor lines
                        float y_dimension;
                        if (invert_cf_plot)
                        {
                            y_dimension = y_offset_ap + (y_scale_ap * total_peak_rms_cf[channel][2]);
                        }
                        else
                        {
                            y_dimension = y_offset_ap - (y_scale_ap * total_peak_rms_cf[channel][2]);
                        }
                        cf_lines.push_back
                        (
                            juce::Line<float>((float)x_offset_ap, y_dimension, (float)x_offset_ap + 300, y_dimension)
                        );
                    }

                    for (int channel = 0; channel < nc; ++channel)
                    {
                        int dr_blocks_ = dr_blocks;
                        int tail_samples = total_samples - dr_channel_block_tail_rms.at(channel);
                        for (size_t i = 0; i < dr_channel_block_rms[channel].size(); ++i)
                        {
                            if ((i == dr_channel_block_rms[channel].size() - 1) && tail_samples > 0)
                            {
                                //rms tail block size to rms block size
                                dr_blocks_ = tail_samples;
                            }
                            //process rms or rms tail block
                            dr_channel_block_rms[channel][i] = std::sqrt(
                                2 * (dr_channel_block_rms[channel][i] / dr_blocks_)
                            );
                        }
                    }

                    for (int channel = 0; channel < dr_channel_block_peaks.size(); ++channel)
                    {
                        std::sort(dr_channel_block_peaks[channel].begin(), dr_channel_block_peaks[channel].end());
                    }

                    //sort rms blocks in ascending order 0.1, 0.2, 0.3
                    for (int channel = 0; channel < dr_channel_block_rms.size(); ++channel)
                    {
                        std::sort(dr_channel_block_rms[channel].begin(), dr_channel_block_rms[channel].end());
                    }

                    int dr_20 = (int)std::round(0.2 * dr_channel_block_rms[0].size());
                    if (dr_20 < 1)
                        throw std::invalid_argument("Too few blocks.\nMinimum 3 seconds of audio. (1)");

                    //calculate channel dynamic range
                    for (int channel = 0; channel < nc; ++channel)
                    {
                        //remove elements not part of rms channel sum
                        dr_channel_block_rms[channel].erase(
                            dr_channel_block_rms[channel].begin(),
                            dr_channel_block_rms[channel].begin() +
                            (dr_channel_block_rms[channel].size() - dr_20)
                        );

                        std::for_each(
                            dr_channel_block_rms[channel].begin(),
                            dr_channel_block_rms[channel].end(),
                            [](float& element) {
                                element = element * element;
                            }
                        );

                        float avg = 0.0f;//average of all elements
                        for (float f : dr_channel_block_rms[channel])
                        {
                            avg += f;
                        }

                        avg = avg / dr_channel_block_rms[0].size();


                        float dr_ch = -20.0f * std::log10
                        (
                            std::sqrt(avg) /
                            dr_channel_block_peaks[channel][dr_channel_block_peaks[channel].size() - 2]
                        );

                        dr_measurements.push_back(dr_ch);
                    }

                    dr_measurements_avg = 0.0f;

                    size_t len_dr = dr_measurements.size();
                    for (int channel = 0; channel < len_dr; ++channel)
                    {
                        //peak [dBFS] here for covenience
                        table_stats_params_strings[channel][1] = juce::String::formatted
                        (
                            "%.2f", db(dr_channel_block_peaks[channel].back(), 1.0f)
                        );

                        //true peak maximums here for convenience
                        table_stats_params_strings[channel][2] = juce::String::formatted
                        (
                            "%.2f", db(true_peak_maximums[channel], 1.0f)
                        );

                        //clipped count here for covenience
                        table_stats_params_strings[channel][3] = juce::String(clipped_samples[channel]);

                        dr_measurements_avg += dr_measurements[channel];
                        table_stats_params_strings[channel][4] = juce::String::formatted("%.2f", dr_measurements[channel]);
                    }
                    dr_measurements_avg = dr_measurements_avg / len_dr;
                    dr_measurements_avg_text = juce::String::formatted("DR %04.1f", dr_measurements_avg);//format as 02.1

                    //free memory
                    dr_channel_block_peaks.clear();
                    dr_channel_block_rms.clear();
                    dr_channel_block_tail_rms.clear();
                    dr_blocks = 0;

                    if (nc < 3)
                    {
                        //integrated loudness, calculate z sums
                        if (ns_step != 0)
                        {
                            for (unsigned long i = 0; i < overlapping_regions.size(); ++i)
                                for (short m = 0; m < nc; ++m)
                                    overlapping_regions[i].sq_sum_filtered_samples[m] /= ns_gate;

                            steps = int((total_samples - ns_gate) / (ns_step)) + 1;
                            size_t last_index = overlapping_regions.size() - steps;
                            for (int i = 0; i < last_index; ++i)
                                overlapping_regions.pop_back();

                            //final integrated loudness calculation
                            calculate_integrated_loudness();
                        }
                        final_integrated_loudness_text = juce::String::formatted("I %04.1f LUFS", l_kg_measured);
                    }
                    else
                    {
                        final_integrated_loudness_text = juce::String::formatted("I [UNKNOWN]");
                    }

                    //place for keep absolute crest factor params
                    ap_crest_strings.clear();
                    ap_crest_strings.resize(nc);

                    //calculate differences between specific frequency
                    //crest factor and overall crest factor
                    for (int i = 0; i < nc; ++i)
                    {
                        if (table_crest_factor_params_strings.size() > 0)
                        {
                            if (table_crest_factor_params_strings[i].size() > 0)
                            {
                                float cf_value_ = 0.0f;
                                int cf_value_index = 0;
                                for (int j = 0; j < len_ap_freq; ++j)
                                {
                                    ap_crest_strings[i].push_back(juce::String(ap_crest[i][j]));
                                    float cf_value = ap_crest[i][j] - total_peak_rms_cf[i][2];
                                    table_crest_factor_params_strings[i][j + 1] = juce::String::formatted("%+.2f", cf_value);
                                    if (cf_value > cf_value_)
                                    {
                                        cf_value_ = cf_value;
                                        cf_value_index = j;
                                    }
                                }
                                ap_peak_index[i] = cf_value_index;
                            }
                        }
                    }
                }
                else
                {
                    //not enough samples for analysis
                    clear();
                    processing_error = juce::String("Too few blocks.\nMinimum 3 seconds of audio.(2)");
                }
            }
        }
        catch (std::exception e)
        {
            clear();
            processing_error = juce::String(e.what());
        }

        //notify GUI to repaint
        sendChangeMessage();
    }
}

void MasVisGtkPluginAudioProcessor::clear()
{
    total_samples = 0;

    histogram_channel_minimums.clear();
    histogram_channel_maximums.clear();
    histogram_bins.clear();
    histogram_paths.clear();

    dr_channel_block_peaks.clear();
    dr_channel_block_rms.clear();
    dr_channel_block_tail_rms.clear();
    dr_measurements.clear();
    dr_measurements_avg = 0.0f;
    dr_measurements_avg_text = juce::String("DR ??.?");

    clipped_samples.clear();

    true_peak_maximums.clear();

    ns_gate = 0;
    ns_step = 0;
    steps = 0;

    //g.clear();
    coeffs.clear();

    overlapping_regions.clear();

    l_kg_measured = 0.0f;

    final_integrated_loudness = 0.0f;
    final_integrated_loudness_text = juce::String("I -??.? LUFS");

    current_samples.clear();
    last_sample_caches.clear();
    previous_y_sample_caches.clear();

    total_peak_rms_cf.clear();

    allpass_crest_factor_paths.clear();
    histogram_paths.clear();
    cf_lines.clear();

    ap_ba.clear();
    ap_peak_index.clear();
    ap_peak.clear();
    ap_rms.clear();
    ap_crest.clear();

    table_crest_factor_params_strings.clear();
    table_stats_params_strings.clear();
}

void MasVisGtkPluginAudioProcessor::prepare_params()
{
    // Init counting variable
    for (int i = 0; i < nc; ++i)
    {
        histogram_channel_minimums.push_back(0.0f);
        histogram_channel_maximums.push_back(0.0f);
        histogram_bins.push_back(std::unordered_map<int, float>());
        histogram_paths.push_back(juce::Path());

        ap_peak_index.push_back(0);

        ap_peak.push_back(std::vector<float>(len_ap_freq, 0.0f));
        ap_rms.push_back(std::vector<float>(len_ap_freq, 0.0f));
        ap_crest.push_back(std::vector<float>(len_ap_freq, 0.0f));

        dr_channel_block_peaks.push_back(std::vector<float>{});
        dr_channel_block_rms.push_back(std::vector<float>{});
        dr_channel_block_tail_rms.push_back(0);

        current_samples.push_back(std::vector<int>(len_ap_freq, 0));
        last_sample_caches.push_back(std::vector<float>(len_ap_freq, 0.0f));
        previous_y_sample_caches.push_back(std::vector<float>(len_ap_freq, 0.0f));

        total_peak_rms_cf.push_back(std::vector<float>{ 0.0f, 0.0f, 0.0f });

        allpass_crest_factor_paths.push_back(juce::Path());
    }

    clipped_samples = std::vector<size_t>(nc, 0);

    true_peak_maximums = std::vector<float>(nc, 0);

    //produce parameters from integrated loudness analysis
    //set_g_weightings(nc);
    set_kfilter_coeffs();
    ns_gate = int(fs * 0.4);
    ns_step = int((1 - 0.75) * ns_gate);

    table_crest_factor_params_strings = std::vector<std::vector<juce::String>>(nc, std::vector<juce::String>(len_ap_freq + 1));
    table_stats_params_strings = std::vector<std::vector<juce::String>>(nc, std::vector<juce::String>(4 + 1));

    //produce parameters from crest factor analysis
    for (int i = 0; i < len_ap_freq; ++i)
    {
        float fc = (float) ap_freqs[i];
        if (fc > (fs / 2.0001))
            fc = fs / (float) 2.0001;
        float rho_b = tan(3.141592653589793f * fc / fs);
        float p_d = (1 - rho_b) / (1 + rho_b);
        ap_ba.push_back(std::vector<float>{ p_d, -1.0, 1.0, -p_d });
    }
}

float MasVisGtkPluginAudioProcessor::db(float a, float b)
{
    float c = a / b;
    if (b == 0)//division by 0
        return -128.0;
    else
        return c = 20 * log10(c);
}

float MasVisGtkPluginAudioProcessor::rms(float mean, int total_samples_)
{
    return std::sqrt(mean / total_samples_);
}

//assign array values into ap_freq, assign ap_freq_px_locations
void MasVisGtkPluginAudioProcessor::set_ap_freqs()
{
    switch (plot_which_bands)
    {
        case 1:
            len_ap_freq = 7;
            ap_freqs = ap_freqs_default;
            ap_freq_px_locations = ap_freq_px_locations_default;
            break;
        case 2:
            len_ap_freq = 10;
            ap_freqs = ap_freqs_10_octave;
            ap_freq_px_locations = ap_freq_px_locations_10_octave;
            break;
        case 3:
            len_ap_freq = 31;
            ap_freqs = ap_freqs_31_octave;
            ap_freq_px_locations = ap_freq_px_locations_31_octave;
            break;
        default:
            break;
    }
}

//multi-channel g-weightings for integrated loudness
//void MasVisGtkPluginAudioProcessor::set_g_weightings(int channels)
//{
//    if (channels == 1)
//    {
//        g = { 1.0f };//copy mono
//    }
//    else if (channels == 2)
//    {
//        g = { 1.0f, 1.0f };//copy stereo or downmix
//    }
//    else//build wightings
//    {
//        g = std::vector<float>(nc, 1.0f);
//    }
//}

void MasVisGtkPluginAudioProcessor::find_true_peaks(juce::dsp::AudioBlock<float>& block)
{
    for (int i = 0; i < nc; i++)
    {
        auto channel_min_max = block.getSingleChannelBlock(i).findMinAndMax();
        float highest_value = std::max(std::abs(channel_min_max.getStart()), std::abs(channel_min_max.getEnd()));
        if (highest_value > true_peak_maximums[i])
            true_peak_maximums[i] = highest_value;
    }
}

void MasVisGtkPluginAudioProcessor::set_kfilter_coeffs()
{
    //pre-filter, high shelf
    double f0 = 1681.974450955533;
    double G = 3.999843853973347;
    double Q = 0.7071752369554196;

    double K = std::tan(3.141592653589793 * f0 / (double)fs);
    double Vh = std::pow(10.0, (G / 20.0));
    double Vb = std::pow(Vh, 0.4996667741545416);

    double a0 = 1.0 + K / Q + K * K;
    double b0 = (Vh + Vb * K / Q + K * K) / a0;
    double b1 = 2.0 * (K * K - Vh) / a0;
    double b2 = (Vh - Vb * K / Q + K * K) / a0;
    double a1 = 2.0 * (K * K - 1.0) / a0;
    double a2 = (1.0 - K / Q + K * K) / a0;

    std::vector<float> b_pre = { (float)b0, (float)b1, (float)b2 };
    std::vector<float> a_pre = { 1.0f, (float)a1, (float)a2 };

    //highpass filter
    f0 = 38.13547087602444;
    Q = 0.5003270373238773;
    K = std::tan(3.141592653589793 * f0 / (double)fs);

    a1 = 2.0 * (K * K - 1.0) / (1.0 + K / Q + K * K);
    a2 = (1.0 - K / Q + K * K) / (1.0 + K / Q + K * K);

    std::vector<float> b_hp{ 1.0f, -2.0f, 1.0f };
    std::vector<float> a_hp{ 1.0f, (float)a1, (float)a2 };

    juce::dsp::ProcessSpec spec
    {
        (double)fs,
        static_cast<juce::uint32>(samples_per_block),
        static_cast<juce::uint32>(nc)
    };
    loudness_filter.prepare(spec);

    // Stage 1: example pre-filter (high-shelf)
    //b_pre{ b0, b1, b2 }; a_pre{ 1.0, a1, a2 }
    *loudness_filter.get<0>().state = juce::dsp::IIR::Coefficients<float>
    (
        b_pre[0], b_pre[1], b_pre[2], a_pre[0], a_pre[1], a_pre[2]
    );

    // Stage 2: high-pass, b_hp{ 1.0, -2.0, 1.0 }; a_hp{ 1.0, a1, a2 };
    *loudness_filter.get<1>().state = juce::dsp::IIR::Coefficients<float>
    (
        b_hp[0], b_hp[1], b_hp[2], a_hp[0], a_hp[1], a_hp[2]
    );

    loudness_filter.reset();//prevent memory of state of another audio
}

void MasVisGtkPluginAudioProcessor::calculate_integrated_loudness()
{
    std::vector<float> l(steps, 0.0f);//log10(0) -Infinity, log10(-1) = NaN

    for (int i = 0; i < steps; ++i)
    {
        for (int ch = 0; ch < nc; ++ch)
            //l[i] += g[ch] * overlapping_regions[i].sq_sum_filtered_samples[ch];
            l[i] += overlapping_regions[i].sq_sum_filtered_samples[ch];
        l[i] = -0.691f + 10.0f * std::log10f(l[i]);
    }

    int j_a_size = 0;
    std::vector<float> sq_sum_values(nc, 0.0f);
    for (int i = 0; i < steps; ++i)
    {
        if (l[i] > gamma_a) {
            for (size_t ch = 0; ch < nc; ++ch)
                sq_sum_values[ch] += overlapping_regions[i].sq_sum_filtered_samples[ch];
            ++j_a_size;
        }
    }

    float channel_sum = 0.0f;
    for (size_t ch = 0; ch < nc; ++ch)
        //channel_sum += (sq_sum_values[ch] / j_a_size) * g[ch];
        channel_sum += (sq_sum_values[ch] / j_a_size);

    float gamma_r = -0.691f + 10.0f * std::log10f(channel_sum) - 10.0f;

    int j_r_size = 0;
    sq_sum_values = std::vector<float>(nc, 0.0f);
    for (int i = 0; i < steps; ++i)
    {
        if (l[i] > gamma_r)
        {
            for (size_t ch = 0; ch < nc; ++ch)
                sq_sum_values[ch] += overlapping_regions[i].sq_sum_filtered_samples[ch];
            ++j_r_size;
        }
    }

    channel_sum = 0.0f;
    for (size_t ch = 0; ch < nc; ++ch)
        //channel_sum += (sq_sum_values[ch] / j_r_size) * g[ch];
        channel_sum += (sq_sum_values[ch] / j_r_size);

    float l_kg = -0.691f + 10.0f * std::log10f(channel_sum);

    l_kg_measured = l_kg;
}

bool MasVisGtkPluginAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* MasVisGtkPluginAudioProcessor::createEditor()
{
    return new MasVisGtkPluginAudioProcessorEditor(*this);
}

void MasVisGtkPluginAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.
}

void MasVisGtkPluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.
}

// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MasVisGtkPluginAudioProcessor();
}
