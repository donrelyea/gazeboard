#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <iostream>

namespace
{

bool writePng (gb::Processor& processor, const juce::File& file, int scale)
{
    processor.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    const int w = editor->getWidth() * scale;
    const int h = editor->getHeight() * scale;
    editor->setSize (w, h);
    juce::Image image (juce::Image::ARGB, w, h, true);
    juce::Graphics graphics (image);
    editor->paintEntireComponent (graphics, true);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    if (! stream.openedOk())
        return false;
    juce::PNGImageFormat png;
    return png.writeImageToStream (image, stream);
}

} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::cerr << "usage: GazeBoardShot output.png [preset index]\n";
        return 1;
    }
    juce::ScopedJuceInitialiser_GUI gui;
    gb::Processor processor;
    int preset = 0;
    int scale = 1;
    if (argc >= 3)
        preset = juce::String (argv[2]).getIntValue();
    if (argc >= 4)
        scale = juce::jmax (1, juce::String (argv[3]).getIntValue());
    processor.setCurrentProgram (juce::jlimit (0, processor.getNumPrograms() - 1, preset));
    juce::File out (argv[1]);
    if (! writePng (processor, out, scale))
    {
        std::cerr << "could not write " << argv[1] << "\n";
        return 1;
    }
    std::cout << "wrote " << out.getFullPathName() << "\n";
    return 0;
}
