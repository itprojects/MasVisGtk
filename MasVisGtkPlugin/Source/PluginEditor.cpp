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

MasVisGtkPluginAudioProcessorEditor::MasVisGtkPluginAudioProcessorEditor(MasVisGtkPluginAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setBufferedToImage(true);//optimal painting

    //listens for signals to GUI to repaint()
    audioProcessor.addChangeListener(this);

    //rectangular TooltipWindow
    tooltip_window.setLookAndFeel(&tooltip_window_look_and_feel);

    addAndMakeVisible(hist_component);
    addAndMakeVisible(ap_cf_component);

    button_invert_plot.setTooltip("Plot paths upside-down (for EQ)");
    button_invert_plot.setToggleState(audioProcessor.invert_cf_plot, juce::sendNotification);
    button_invert_plot.setColour(juce::ToggleButton::textColourId, main_text_colour);
    button_invert_plot.onClick = [this]() {
        audioProcessor.invert_cf_plot = button_invert_plot.getToggleState();
    };
    addAndMakeVisible(button_invert_plot);

    drawable_normal_info = juce::Drawable::createFromSVGString(svg_string_normal_info);

    drawable_highlight_info = juce::Drawable::createFromSVGString(svg_string_highlight_info);

    button_info.setTooltip("See DR range chart");
    button_info.setImages(drawable_normal_info.get(), drawable_highlight_info.get());
    button_info.onClick = [this]() {
        DynamicRangeChart* popup = new DynamicRangeChart(
            "Dynamic Range Chart",
            juce::Colours::black,
            true
        );
        popup->setVisible(true);
    };
    addAndMakeVisible(button_info);

    drawable_normal_copy_params = juce::Drawable::createFromSVGString(svg_string_normal_copy_params);

    drawable_highlight_copy_params = juce::Drawable::createFromSVGString(svg_string_highlight_copy_params);

    button_copy_params.setTooltip("Show AP Measurements as Text");
    button_copy_params.setImages(drawable_normal_copy_params.get(), drawable_highlight_copy_params.get());
    button_copy_params.onClick = [this]() {
        auto parameters = juce::String("Frequencies [Hz], Delta N-th Channel Gains [dB]\n===============================================\n");
        for (int i = 0; i < audioProcessor.len_ap_freq;++i)
        {
            parameters += juce::String(audioProcessor.ap_freqs[i]);
            if (i == audioProcessor.len_ap_freq - 1)
                continue;
            else
                parameters += juce::String(", ");
        }
        
        parameters << juce::String("\n");

        for (int i = 0; i < audioProcessor.table_crest_factor_params_strings.size();++i)
        {
            size_t loop_size = audioProcessor.table_crest_factor_params_strings[i].size();
            for (int j = 1; j < loop_size;++j)
            {
                parameters += audioProcessor.table_crest_factor_params_strings[i][j];
                if (j == loop_size - 1)
                    continue;
                else
                    parameters += juce::String(", ");
            }
            parameters += juce::String("\n");
        }

        TextResultsTableWindow* popup = new TextResultsTableWindow(
            "Allpass Crest Factor Table Parameters",
            juce::Colours::black,
            true,
            parameters.removeCharacters("+")
        );
        popup->setVisible(true);
    };
    addAndMakeVisible(button_copy_params);

    drawable_normal_reset = juce::Drawable::createFromSVGString(svg_string_normal_reset);

    drawable_highlight_reset = juce::Drawable::createFromSVGString(svg_string_highlight_reset);

    button_reset.setTooltip("Clear Plot");
    button_reset.setImages(drawable_normal_reset.get(), drawable_highlight_reset.get());
    button_reset.onClick = [this]() {
        clear();
    };
    addAndMakeVisible(button_reset);

    drawable_normal_enable_disable_operations = juce::Drawable::createFromSVGString(
        svg_string_normal_enable_disable_operations
    );

    drawable_highlight_enable_disable_operations = juce::Drawable::createFromSVGString(
        svg_string_highlight_enable_disable_operations
    );

    button_enable_disable_operations.setTooltip("Enable or disable");
    button_enable_disable_operations.setClickingTogglesState(true);
    button_enable_disable_operations.setImages(
        drawable_normal_enable_disable_operations.get(),//normalImage
        drawable_normal_enable_disable_operations.get(),//overImage
        drawable_normal_enable_disable_operations.get(),//downImage
        drawable_normal_enable_disable_operations.get(),//disabledImage
        drawable_highlight_enable_disable_operations.get(),//normalImageOn
        drawable_highlight_enable_disable_operations.get(),//overImageOn
        drawable_highlight_enable_disable_operations.get(),//downImageOn
        drawable_normal_enable_disable_operations.get()//disabledImageOn
    );
    button_enable_disable_operations.setToggleState(
        audioProcessor.is_plugin_enabled,
        juce::NotificationType::dontSendNotification
    );
    button_enable_disable_operations.setColour(
        //background colour, when enabled
        juce::DrawableButton::backgroundOnColourId,
        juce::Colours::transparentWhite
    );
    button_enable_disable_operations.onClick = [this]() {
        audioProcessor.is_plugin_enabled = button_enable_disable_operations.getToggleState();
    };
    addAndMakeVisible(button_enable_disable_operations);

    combo_plot_bands.setEditableText(false);
    combo_plot_bands.setTooltip("Frequencies/Bands for Allpass Crest Factor Plot");
    combo_plot_bands.setColour(juce::ComboBox::textColourId, main_text_colour);
    combo_plot_bands.addItem("7 QUICK FREQs", 1);
    combo_plot_bands.addItem("10 ISO 266", 2);
    combo_plot_bands.addItem("31 1/3 OCTAVES", 3);
    combo_plot_bands.setJustificationType(juce::Justification::centred);
    combo_plot_bands.onChange = [this] {
        audioProcessor.plot_which_bands = combo_plot_bands.getSelectedId();
        audioProcessor.set_ap_freqs();
    };
    combo_plot_bands.setSelectedId(2);
    addAndMakeVisible(combo_plot_bands);

    //initial crest factor table
    //link data in AudioProcessor with APTableModel
    audioProcessor.table_crest_factor_params_strings = std::vector<std::vector<juce::String>>();
    table_crest_factor.model.data = &audioProcessor.table_crest_factor_params_strings;
    table_crest_factor.model.ap_peak_index = &audioProcessor.ap_peak_index;
    table_crest_factor.model.table_init_done = true;
    table_crest_factor.model.audio_colours = &audio_colours;
    table_crest_factor.model.shade_colour_look_and_feel1 = shade_colour_look_and_feel1;
    table_crest_factor.model.shade_colour1 = shade_colour_look_and_feel1.brighter(0.06f);
    table_crest_factor.model.shade_colour2 = shade_colour_look_and_feel1.brighter(0.2f);
    addAndMakeVisible(table_crest_factor);

    //initial stats table
    //link data in AudioProcessor with StatsTableModel
    audioProcessor.table_stats_params_strings = std::vector<std::vector<juce::String>>();
    table_stats.model.data = &audioProcessor.table_stats_params_strings;
    table_stats.model.table_init_done = true;
    table_stats.model.audio_colours = &audio_colours;
    table_stats.model.shade_colour_look_and_feel1 = shade_colour_look_and_feel1;
    table_stats.model.shade_colour1 = shade_colour_look_and_feel1.brighter(0.06f);
    table_stats.model.shade_colour2 = shade_colour_look_and_feel1.brighter(0.2f);
    addAndMakeVisible(table_stats);

    //display the description of the channel layout
    label_channel_layout_description.setJustificationType(juce::Justification::centred);
    label_channel_layout_description.setTooltip("Channel Layout Description");
    label_channel_layout_description.setColour(juce::Label::textColourId, main_text_colour);
    label_channel_layout_description.setColour(juce::Label::backgroundColourId, shade_colour_look_and_feel1);
    label_channel_layout_description.setText(audioProcessor.channel_layout_description, juce::dontSendNotification);    
    addAndMakeVisible(label_channel_layout_description);

    //average dymanic range
    label_dr.setJustificationType(juce::Justification::centred);
    label_dr.setColour(juce::Label::textColourId, main_text_colour);
    label_dr.setColour(juce::Label::backgroundColourId, shade_colour_look_and_feel1);
    label_dr.setTooltip("DR Meter\nAverage Dynamic Range");
    label_dr.setText("DR 99.1", juce::dontSendNotification);
    addAndMakeVisible(label_dr);

    //integrated loudness
    label_integrated_loudness.setJustificationType(juce::Justification::centred);
    label_integrated_loudness.setColour(juce::TextButton::textColourOffId, main_text_colour);
    label_integrated_loudness.setTooltip("Integrated Loudness [LUFS]");
    label_integrated_loudness.setText("I -??.? LUFS", juce::dontSendNotification);
    label_integrated_loudness.setColour(juce::Label::textColourId, main_text_colour);
    label_integrated_loudness.setColour(juce::Label::backgroundColourId, shade_colour_look_and_feel1);
    addAndMakeVisible(label_integrated_loudness);

    setSize(964, 516);//window size, 5px pading
    setResizable(false, false);
}

MasVisGtkPluginAudioProcessorEditor::~MasVisGtkPluginAudioProcessorEditor()
{
    audioProcessor.removeChangeListener(this);
    tooltip_window.setLookAndFeel(nullptr);
}

void MasVisGtkPluginAudioProcessorEditor::paint(juce::Graphics& g)
{
    //check GUI does need to paint
    if (audioProcessor.ready_to_paint)
    {
        //component is opaque, so we must completely
        //fill the background with a solid colour
        g.fillAll(juce::Colours::black);

        hist_component.repaint();
        ap_cf_component.repaint();

        //reset columns, if files have changed (mono, stereo, etc.)
        table_crest_factor.reset_columns(audioProcessor.len_ap_freq, audioProcessor.ap_freqs);
        table_crest_factor.table.updateContent();

        //reset columns, if files have changed
        table_stats.reset_columns(4);
        table_stats.table.updateContent();

        //reset dynamic range display
        label_dr.setText(audioProcessor.dr_measurements_avg_text, juce::dontSendNotification);

        //paint dynamic range meter background
        switch ((int)audioProcessor.dr_measurements_avg)
        {
            case 1:
            case 2:
            case 3:
            case 4:
            case 5:
            case 6:
            case 7:
                label_dr.setColour(label_dr.textColourId, shade_colour_look_and_feel1);
                label_dr.setColour(label_dr.backgroundColourId, dr_style07);
                break;
            case 8:
                label_dr.setColour(label_dr.textColourId, shade_colour_look_and_feel1);
                label_dr.setColour(label_dr.backgroundColourId, dr_style08);
                break;
            case 9:
                label_dr.setColour(label_dr.textColourId, shade_colour_look_and_feel1);
                label_dr.setColour(label_dr.backgroundColourId, dr_style09);
                break;
            case 10:
                label_dr.setColour(label_dr.textColourId, shade_colour_look_and_feel1);
                label_dr.setColour(label_dr.backgroundColourId, dr_style10);
                break;
            case 11:
                label_dr.setColour(label_dr.textColourId, shade_colour_look_and_feel1);
                label_dr.setColour(label_dr.backgroundColourId, dr_style11);
                break;
            case 12:
                label_dr.setColour(label_dr.textColourId, shade_colour_look_and_feel1);
                label_dr.setColour(label_dr.backgroundColourId, dr_style12);
                break;
            case 13:
                label_dr.setColour(label_dr.textColourId, shade_colour_look_and_feel1);
                label_dr.setColour(label_dr.backgroundColourId, dr_style13);
                break;
            case 14:
                label_dr.setColour(label_dr.textColourId, shade_colour_look_and_feel1);
                label_dr.setColour(label_dr.backgroundColourId, dr_style14);
                break;
            default:
                label_dr.setColour(label_dr.textColourId, main_text_colour);
                label_dr.setColour(label_dr.backgroundColourId, shade_colour_look_and_feel1);
                break;
        }

        //reset integrated loudness display    
        label_integrated_loudness.setText(audioProcessor.final_integrated_loudness_text, juce::dontSendNotification);
    }

    //finished painting
    if (audioProcessor.ready_to_paint)
        audioProcessor.ready_to_paint = false;
}

//update UI components
void MasVisGtkPluginAudioProcessorEditor::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    if (source == &audioProcessor) {
        audioProcessor.ready_to_paint = true;
        repaint();

        //show any errors in popup
        if (audioProcessor.processing_error.length() > 0)
        {
            //show alert on exception
            juce::AlertWindow alertWindow("", "", juce::AlertWindow::WarningIcon);
            alertWindow.showMessageBoxAsync(
                juce::AlertWindow::WarningIcon,
                "Error Details",
                audioProcessor.processing_error,
                "Dismiss",
                this,
                NULL
            );
        }
    }
}

void MasVisGtkPluginAudioProcessorEditor::clear()
{
    audioProcessor.clear();
    audioProcessor.prepare_params();
    audioProcessor.ready_to_paint = true;
    repaint();
}

//size and placement
void MasVisGtkPluginAudioProcessorEditor::resized()
{
    hist_component.setBounds(5, 5, 600, 315);
    ap_cf_component.setBounds(605, 5, 356, 315);
    table_crest_factor.setBounds(5, 330, 600, 82);
    table_stats.setBounds(5, 429, 600, 82);
    button_invert_plot.setBounds(727, 330, 177, 30);
    combo_plot_bands.setBounds(689, 370, 201, 30);
    button_copy_params.setBounds(635, 370, 30, 30);
    label_channel_layout_description.setBounds(689, 370+50, 201, 30);
    button_reset.setBounds(907, 370, 30, 30);
    label_dr.setBounds(689, 469, 70, 30);
    label_integrated_loudness.setBounds(766, 469, 124, 30);
    button_info.setBounds(635, 469, 30, 30);
    button_enable_disable_operations.setBounds(907, 469, 30, 30);
}
