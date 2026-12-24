#pragma once

class CAEStreamTransformer
{
    unsigned char key[16];

public:
    CAEStreamTransformer()
    {
        Initialise();
    }
    ~CAEStreamTransformer() {}
    void TransformBuffer(void* buffer, unsigned long bufferSize, unsigned long virtualOffset);

private:
    void Initialise();
};
