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

//style class for rectangular TooltipWindow(s)
class TooltipWindowLookAndFeel : public juce::LookAndFeel_V4
{
    void drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) override
    {
        juce::Rectangle<int> bounds(width, height);

        g.setColour(findColour(juce::TooltipWindow::backgroundColourId));
        g.fillRect(bounds);//rectangular corners

        g.setColour(juce::Colours::bisque);//(findColour(juce::TooltipWindow::outlineColourId));
        g.drawRect(bounds);//rectangular outline

        g.setColour(juce::Colours::bisque);//(findColour(juce::TooltipWindow::textColourId));
        g.drawFittedText(text,0, 0, width,  height,  juce::Justification::centred, -1, 0);
    }
};