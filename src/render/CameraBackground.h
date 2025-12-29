class CameraBackground {
public:
    CameraBackground();
    void draw() const; // drawFullscreenQuad()
};

// void drawFullscreenQuad() {
//     static unsigned int quadVAO = 0;
//     if (quadVAO == 0) {
//         float quadVertices[] = {
//             // positions   // texCoords
//             -1.0f,  1.0f, 0.0f, 1.0f,
//             -1.0f, -1.0f, 0.0f, 0.0f,
//              1.0f, -1.0f, 1.0f, 0.0f,

//             -1.0f,  1.0f, 0.0f, 1.0f,
//              1.0f, -1.0f, 1.0f, 0.0f,
//              1.0f,  1.0f, 1.0f, 1.0f
//         };
//         unsigned int quadVBO;
//         glGenVertexArrays(1, &quadVAO);
//         glGenBuffers(1, &quadVBO);
//         glBindVertexArray(quadVAO);
//         glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
//         glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);
//         glEnableVertexAttribArray(0); // pos
//         glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
//         glEnableVertexAttribArray(1); // texCoords
//         glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
//     }
//     glBindVertexArray(quadVAO);
//     glDrawArrays(GL_TRIANGLES, 0, 6);
//     glBindVertexArray(0);
// }
