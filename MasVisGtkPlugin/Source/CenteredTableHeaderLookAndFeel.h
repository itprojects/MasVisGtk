/*
Copyright 2026 ITProjects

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

//style class for centered table column headers
class CenteredTableHeaderLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::Font bold_font = juce::Font(juce::FontOptions(14.0f, juce::Font::bold));
    void drawTableHeaderColumn(
        juce::Graphics& g,
        juce::TableHeaderComponent& header,
        const juce::String& columnName,
        int columnId,
        int width,
        int height,
        bool isMouseOver,
        bool isMouseDown,
        int columnFlags
    ) //override
    {
        g.setColour(header.findColour(juce::TableHeaderComponent::textColourId));
        g.setFont(bold_font);
        g.drawText(columnName, 0, 0, width, height, juce::Justification::centred, true);
    }
};