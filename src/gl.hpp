#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>

namespace sushi::gl {

using ProcLoader = void* (*)(const char* name);

bool load(ProcLoader loader);   // fetch extension function pointers
bool hasExtension(const char* name);
std::string shaderLog(GLuint id, bool program);
void checkGl(const char* what); // print (not throw) GL error; debug

// --- shader program ---
class Program {
public:
    Program() = default;
    ~Program();
    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;
    Program(Program&& o) noexcept { *this = std::move(o); }
    Program& operator=(Program&& o) noexcept;

    bool build(const std::string& vsSource, const std::string& fsSource, const std::string& name = "");
    GLuint id() const { return id_; }
    void use() const;
    int uniform(const std::string& name);  // cached location, -1 if none
    void set1i(const std::string& n, int v);
    void set1f(const std::string& n, float v);
    void set2f(const std::string& n, float x, float y);
    void set3f(const std::string& n, float x, float y, float z);
    void set3f(const std::string& n, const glm::vec3& v);
    void set4f(const std::string& n, float x, float y, float z, float w);
    void set4fv(const std::string& n, const float* v, int count = 1);
    void setMat4(const std::string& n, const glm::mat4& m);
    void setMat4Array(const std::string& n, const float* m16, int count);  // column-major
    void setMat4Array(const std::string& n, const std::vector<glm::mat4>& ms);

private:
    GLuint id_ = 0;
    std::unordered_map<std::string, int> cache_;
};

// --- canonical vertex + mesh ---
// stride 112 bytes
struct CanonicalVertex {
    float pos[3];     // 0
    float normal[3];  // 12
    float uv[2];      // 24
    float w[4];       // 32  blend weights
    float idx[4];     // 48  blend indices (0..n) as floats
    float color[4];   // 64
    float tangent[3]; // 80
    float binormal[3];// 92
    float uv1[2];     // 104 secondary UV (lightmap/opacity)
};
constexpr int kCanonicalStride = 12 + 12 + 8 + 16 + 16 + 16 + 12 + 12 + 8;  // 112

class Mesh {
public:
    Mesh() = default;
    ~Mesh();
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    void upload(const std::vector<CanonicalVertex>& verts, const std::vector<uint32_t>& indices);
    void uploadRaw(const void* vertexData, size_t vertexBytes, const uint32_t* indices, size_t indexCount, int stride,
                   const std::vector<std::pair<int, int>>& attribs);  // not used
    void draw(uint32_t start, uint32_t count) const;
    void drawAll() const;
    size_t indexCount() const { return indexCount_; }
    bool valid() const { return vbo_ != 0 && ibo_ != 0 && indexCount_ > 0; }

private:
    GLuint vbo_ = 0, ibo_ = 0;
    size_t indexCount_ = 0;
    // When set, draw binds this interleaved layout instead of canonical attributes.
    std::vector<std::pair<int, int>> rawAttribs_;
};

// attribute locations
constexpr int kAttrPosition = 0;
constexpr int kAttrNormal = 1;
constexpr int kAttrTexcoord = 2;
constexpr int kAttrBlendWeight = 3;
constexpr int kAttrBlendIndices = 4;
constexpr int kAttrColor = 5;
constexpr int kAttrTangent = 6;
constexpr int kAttrBinormal = 7;
constexpr int kAttrTexcoord1 = 10;

// --- texture ---
class Texture {
public:
    Texture() = default;
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    bool uploadRgba8(uint32_t w, uint32_t h, const uint8_t* rgba);      // single level
    bool uploadMipRgba8(const std::vector<uint32_t>& ws, const std::vector<uint32_t>& hs, const std::vector<std::vector<uint8_t>>& levels);  // not used
    bool uploadLevels(const std::vector<std::vector<uint8_t>>& rgbaLevels, uint32_t w, uint32_t h);  // RGBA8 mip chain
    bool uploadCompressed(const std::vector<std::vector<uint8_t>>& blocksLevels, uint32_t w, uint32_t h, GLenum internalFormat,
                          size_t bytesPerBlock, uint32_t blockW = 4, uint32_t blockH = 4);
    bool uploadCubeRgba8(uint32_t w, uint32_t h, const uint8_t* const faces[6]);
    bool uploadCubeLevels(uint32_t w, uint32_t h, const std::vector<std::vector<uint8_t>>& faceRgba);  // base level per face
    bool uploadCubeCompressed(uint32_t w, uint32_t h, const std::vector<std::vector<uint8_t>>& faceBlocks, GLenum internalFormat,
                              size_t bytesPerBlock);
    void setWrap(bool clampU, bool clampV, bool mipmaps, bool nearest = false);
    void bind(GLenum unit = 0) const;   // GL_TEXTURE0 + unit
    void generateMipmaps();
    GLuint id() const { return id_; }
    bool valid() const { return id_ != 0; }
    uint32_t width() const { return w_; }
    uint32_t height() const { return h_; }
    bool compressed() const { return compressed_; }

private:
    GLuint id_ = 0;
    uint32_t w_ = 0, h_ = 0;
    bool compressed_ = false;
    bool mipmaps_ = false;
    GLenum target_ = GL_TEXTURE_2D;
};

// --- framebuffer object ---
class Fbo {
public:
    Fbo() = default;
    ~Fbo();
    Fbo(const Fbo&) = delete;
    Fbo& operator=(const Fbo&) = delete;

    bool create(uint32_t w, uint32_t h);      // color + depth renderbuffer
    bool createShadow(uint32_t w, uint32_t h); // color + depth renderbuffer (shadow values in color)
    void bind() const;
    void unbind() const;                       // back to window framebuffer
    void bindColor(GLenum unit, const char* /*unused*/ = nullptr) const;  // bind color texture
    GLuint colorTexture() const { return colorTex_; }
    uint32_t width() const { return w_; }
    uint32_t height() const { return h_; }
    bool valid() const { return fbo_ != 0 && complete_; }

private:
    GLuint fbo_ = 0, colorTex_ = 0, depthRbo_ = 0;
    uint32_t w_ = 0, h_ = 0;
    bool complete_ = false;
};

// proc pointers
extern PFNGLGENBUFFERSPROC pfnGenBuffers;
extern PFNGLDELETEBUFFERSPROC pfnDeleteBuffers;
extern PFNGLBINDBUFFERPROC pfnBindBuffer;
extern PFNGLBUFFERDATAPROC pfnBufferData;
extern PFNGLBUFFERSUBDATAPROC pfnBufferSubData;
extern PFNGLCREATESHADERPROC pfnCreateShader;
extern PFNGLSHADERSOURCEPROC pfnShaderSource;
extern PFNGLCOMPILESHADERPROC pfnCompileShader;
extern PFNGLGETSHADERIVPROC pfnGetShaderiv;
extern PFNGLGETSHADERINFOLOGPROC pfnGetShaderInfoLog;
extern PFNGLCREATEPROGRAMPROC pfnCreateProgram;
extern PFNGLATTACHSHADERPROC pfnAttachShader;
extern PFNGLBINDATTRIBLOCATIONPROC pfnBindAttribLocation;
extern PFNGLGETATTRIBLOCATIONPROC pfnGetAttribLocation;
extern PFNGLVALIDATEPROGRAMPROC pfnValidateProgram;
extern PFNGLLINKPROGRAMPROC pfnLinkProgram;
extern PFNGLGETPROGRAMIVPROC pfnGetProgramiv;
extern PFNGLGETPROGRAMINFOLOGPROC pfnGetProgramInfoLog;
extern PFNGLDELETESHADERPROC pfnDeleteShader;
extern PFNGLDELETEPROGRAMPROC pfnDeleteProgram;
extern PFNGLUSEPROGRAMPROC pfnUseProgram;
extern PFNGLGETUNIFORMLOCATIONPROC pfnGetUniformLocation;
extern PFNGLUNIFORM1IPROC pfnUniform1i;
extern PFNGLUNIFORM1FPROC pfnUniform1f;
extern PFNGLUNIFORM3FPROC pfnUniform3f;
extern PFNGLUNIFORM3FVPROC pfnUniform3fv;
extern PFNGLUNIFORM4FPROC pfnUniform4f;
extern PFNGLUNIFORM4FVPROC pfnUniform4fv;
extern PFNGLUNIFORMMATRIX4FVPROC pfnUniformMatrix4fv;
extern PFNGLVERTEXATTRIBPOINTERPROC pfnVertexAttribPointer;
extern PFNGLENABLEVERTEXATTRIBARRAYPROC pfnEnableVertexAttribArray;
extern PFNGLDISABLEVERTEXATTRIBARRAYPROC pfnDisableVertexAttribArray;
extern PFNGLACTIVETEXTUREPROC pfnActiveTexture;
extern PFNGLCOMPRESSEDTEXIMAGE2DPROC pfnCompressedTexImage2D;
extern PFNGLGENERATEMIPMAPPROC pfnGenerateMipmap;
extern PFNGLGENFRAMEBUFFERSPROC pfnGenFramebuffers;
extern PFNGLDELETEFRAMEBUFFERSPROC pfnDeleteFramebuffers;
extern PFNGLBINDFRAMEBUFFERPROC pfnBindFramebuffer;
extern PFNGLFRAMEBUFFERTEXTURE2DPROC pfnFramebufferTexture2D;
extern PFNGLCHECKFRAMEBUFFERSTATUSPROC pfnCheckFramebufferStatus;
extern PFNGLGENRENDERBUFFERSPROC pfnGenRenderbuffers;
extern PFNGLDELETERENDERBUFFERSPROC pfnDeleteRenderbuffers;
extern PFNGLBINDRENDERBUFFERPROC pfnBindRenderbuffer;
extern PFNGLRENDERBUFFERSTORAGEPROC pfnRenderbufferStorage;
extern PFNGLFRAMEBUFFERRENDERBUFFERPROC pfnFramebufferRenderbuffer;

}  // namespace sushi::gl
