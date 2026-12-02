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

#pragma once

#include <JuceHeader.h>
#include "CenteredTableHeaderLookAndFeel.h"
#include "StatsTableModel.h"

class StatsTableComponent : public juce::Component
{
public:
    StatsTableComponent()
    {
        table.autoSizeAllColumns();
        table.getHeader().addColumn("channel_stats", 1, 120, 120, 120, flags);
        ++n_columns;
        table.setModel(&model);
        addAndMakeVisible(table);
        setSize(600, 85);//change to make larger (with scrollbars)
    }

    //reset columns, if files have changed
    void reset_columns(size_t n_cols)
    {
        if (n_columns != n_cols)
        {
            table.getHeader().removeAllColumns();
            table.getHeader().addColumn(juce::String("Channel"), 1, 68, 68, 68, flags);
            for (int i = 0; i < n_cols; ++i) {
                table.getHeader().addColumn(juce::String(col_headers[i]), 2 + i, 133, 133, 133, flags);
                table.getHeader().setLookAndFeel(&header_look_and_feel);
            }
        }
    }

    void resized() override
    {
        table.setBounds(getLocalBounds());
    }

    StatsTableModel model;
    juce::TableListBox table;

private:
    int n_columns = 0;
    juce::String col_headers[4] = {
        juce::String("Sample Peak dBFS"),
        juce::String("True Peak dBTP"),
        juce::String("#Clipped >=0dB"),
        juce::String("Dynamic Range")
    };

    //prevent column moving/dragging
    const int flags = juce::TableHeaderComponent::defaultFlags & ~juce::TableHeaderComponent::draggable;

    CenteredTableHeaderLookAndFeel header_look_and_feel;
};