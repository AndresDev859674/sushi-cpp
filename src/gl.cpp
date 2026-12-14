#include "gl.hpp"

#include <cstdio>
#include <cstring>

namespace sushi::gl {

PFNGLGENBUFFERSPROC pfnGenBuffers = nullptr;
PFNGLDELETEBUFFERSPROC pfnDeleteBuffers = nullptr;
PFNGLBINDBUFFERPROC pfnBindBuffer = nullptr;
PFNGLBUFFERDATAPROC pfnBufferData = nullptr;
PFNGLBUFFERSUBDATAPROC pfnBufferSubData = nullptr;
PFNGLCREATESHADERPROC pfnCreateShader = nullptr;
PFNGLSHADERSOURCEPROC pfnShaderSource = nullptr;
PFNGLCOMPILESHADERPROC pfnCompileShader = nullptr;
PFNGLGETSHADERIVPROC pfnGetShaderiv = nullptr;
PFNGLGETSHADERINFOLOGPROC pfnGetShaderInfoLog = nullptr;
PFNGLCREATEPROGRAMPROC pfnCreateProgram = nullptr;
PFNGLATTACHSHADERPROC pfnAttachShader = nullptr;
PFNGLBINDATTRIBLOCATIONPROC pfnBindAttribLocation = nullptr;
PFNGLGETATTRIBLOCATIONPROC pfnGetAttribLocation = nullptr;
PFNGLVALIDATEPROGRAMPROC pfnValidateProgram = nullptr;
PFNGLLINKPROGRAMPROC pfnLinkProgram = nullptr;
PFNGLGETPROGRAMIVPROC pfnGetProgramiv = nullptr;
PFNGLGETPROGRAMINFOLOGPROC pfnGetProgramInfoLog = nullptr;
PFNGLDELETESHADERPROC pfnDeleteShader = nullptr;
PFNGLDELETEPROGRAMPROC pfnDeleteProgram = nullptr;
PFNGLUSEPROGRAMPROC pfnUseProgram = nullptr;
PFNGLGETUNIFORMLOCATIONPROC pfnGetUniformLocation = nullptr;
PFNGLUNIFORM1IPROC pfnUniform1i = nullptr;
PFNGLUNIFORM2FPROC pfnUniform2f = nullptr;
PFNGLUNIFORM1FPROC pfnUniform1f = nullptr;
PFNGLUNIFORM3FPROC pfnUniform3f = nullptr;
PFNGLUNIFORM3FVPROC pfnUniform3fv = nullptr;
PFNGLUNIFORM4FPROC pfnUniform4f = nullptr;
PFNGLUNIFORM4FVPROC pfnUniform4fv = nullptr;
PFNGLUNIFORMMATRIX4FVPROC pfnUniformMatrix4fv = nullptr;
PFNGLVERTEXATTRIBPOINTERPROC pfnVertexAttribPointer = nullptr;
PFNGLENABLEVERTEXATTRIBARRAYPROC pfnEnableVertexAttribArray = nullptr;
PFNGLDISABLEVERTEXATTRIBARRAYPROC pfnDisableVertexAttribArray = nullptr;
PFNGLACTIVETEXTUREPROC pfnActiveTexture = nullptr;
PFNGLCOMPRESSEDTEXIMAGE2DPROC pfnCompressedTexImage2D = nullptr;
PFNGLGENERATEMIPMAPPROC pfnGenerateMipmap = nullptr;
PFNGLGENFRAMEBUFFERSPROC pfnGenFramebuffers = nullptr;
PFNGLDELETEFRAMEBUFFERSPROC pfnDeleteFramebuffers = nullptr;
PFNGLBINDFRAMEBUFFERPROC pfnBindFramebuffer = nullptr;
PFNGLFRAMEBUFFERTEXTURE2DPROC pfnFramebufferTexture2D = nullptr;
PFNGLCHECKFRAMEBUFFERSTATUSPROC pfnCheckFramebufferStatus = nullptr;
PFNGLGENRENDERBUFFERSPROC pfnGenRenderbuffers = nullptr;
PFNGLDELETERENDERBUFFERSPROC pfnDeleteRenderbuffers = nullptr;
PFNGLBINDRENDERBUFFERPROC pfnBindRenderbuffer = nullptr;
PFNGLRENDERBUFFERSTORAGEPROC pfnRenderbufferStorage = nullptr;
PFNGLFRAMEBUFFERRENDERBUFFERPROC pfnFramebufferRenderbuffer = nullptr;

namespace {

ProcLoader g_loader = nullptr;

void* proc(const char* name) {
    if (!g_loader) return nullptr;
    if (void* p = g_loader(name)) return p;
    // try ARB / EXT fallbacks
    std::string arb = std::string(name) + "ARB";
    if (void* p = g_loader(arb.c_str())) return p;
    std::string ext = std::string(name) + "EXT";
    if (void* p = g_loader(ext.c_str())) return p;
    return nullptr;
}

template <typename T>
void loadProc(T& out, const char* name) {
    out = reinterpret_cast<T>(proc(name));
}

}  // namespace

bool load(ProcLoader loader) {
    g_loader = loader;
    loadProc(pfnGenBuffers, "glGenBuffers");
    loadProc(pfnDeleteBuffers, "glDeleteBuffers");
    loadProc(pfnBindBuffer, "glBindBuffer");
    loadProc(pfnBufferData, "glBufferData");
    loadProc(pfnBufferSubData, "glBufferSubData");
    loadProc(pfnCreateShader, "glCreateShader");
    loadProc(pfnShaderSource, "glShaderSource");
    loadProc(pfnCompileShader, "glCompileShader");
    loadProc(pfnGetShaderiv, "glGetShaderiv");
    loadProc(pfnGetShaderInfoLog, "glGetShaderInfoLog");
    loadProc(pfnCreateProgram, "glCreateProgram");
    loadProc(pfnAttachShader, "glAttachShader");
    loadProc(pfnBindAttribLocation, "glBindAttribLocation");
    loadProc(pfnGetAttribLocation, "glGetAttribLocation");
    loadProc(pfnValidateProgram, "glValidateProgram");
    loadProc(pfnLinkProgram, "glLinkProgram");
    loadProc(pfnGetProgramiv, "glGetProgramiv");
    loadProc(pfnGetProgramInfoLog, "glGetProgramInfoLog");
    loadProc(pfnDeleteShader, "glDeleteShader");
    loadProc(pfnDeleteProgram, "glDeleteProgram");
    loadProc(pfnUseProgram, "glUseProgram");
    loadProc(pfnGetUniformLocation, "glGetUniformLocation");
    loadProc(pfnUniform1i, "glUniform1i");
    loadProc(pfnUniform2f, "glUniform2f");
    loadProc(pfnUniform1f, "glUniform1f");
    loadProc(pfnUniform3f, "glUniform3f");
    loadProc(pfnUniform3fv, "glUniform3fv");
    loadProc(pfnUniform4f, "glUniform4f");
    loadProc(pfnUniform4fv, "glUniform4fv");
    loadProc(pfnUniformMatrix4fv, "glUniformMatrix4fv");
    loadProc(pfnVertexAttribPointer, "glVertexAttribPointer");
    loadProc(pfnEnableVertexAttribArray, "glEnableVertexAttribArray");
    loadProc(pfnDisableVertexAttribArray, "glDisableVertexAttribArray");
    loadProc(pfnActiveTexture, "glActiveTexture");
    loadProc(pfnCompressedTexImage2D, "glCompressedTexImage2D");
    loadProc(pfnGenerateMipmap, "glGenerateMipmap");
    loadProc(pfnGenFramebuffers, "glGenFramebuffers");
    loadProc(pfnDeleteFramebuffers, "glDeleteFramebuffers");
    loadProc(pfnBindFramebuffer, "glBindFramebuffer");
    loadProc(pfnFramebufferTexture2D, "glFramebufferTexture2D");
    loadProc(pfnCheckFramebufferStatus, "glCheckFramebufferStatus");
    loadProc(pfnGenRenderbuffers, "glGenRenderbuffers");
    loadProc(pfnDeleteRenderbuffers, "glDeleteRenderbuffers");
    loadProc(pfnBindRenderbuffer, "glBindRenderbuffer");
    loadProc(pfnRenderbufferStorage, "glRenderbufferStorage");
    loadProc(pfnFramebufferRenderbuffer, "glFramebufferRenderbuffer");

    bool ok = pfnGenBuffers && pfnBindBuffer && pfnBufferData && pfnCreateShader && pfnCreateProgram && pfnUseProgram;
    return ok;
}

bool hasExtension(const char* name) {
    const char* exts = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
    if (!exts) return false;
    std::string list(exts);
    size_t pos = 0;
    while (pos < list.size()) {
        size_t end = list.find(' ', pos);
        if (end == std::string::npos) end = list.size();
        if (list.substr(pos, end - pos) == name) return true;
        pos = end + 1;
    }
    return false;
}

std::string shaderLog(GLuint id, bool program) {
    GLint len = 0;
    if (program) pfnGetProgramiv(id, GL_INFO_LOG_LENGTH, &len);
    else pfnGetShaderiv(id, GL_INFO_LOG_LENGTH, &len);
    if (len <= 1) return "";
    std::vector<char> buf(static_cast<size_t>(len));
    if (program) pfnGetProgramInfoLog(id, len, nullptr, buf.data());
    else pfnGetShaderInfoLog(id, len, nullptr, buf.data());
    return std::string(buf.data());
}

void checkGl(const char* what) {
    GLenum e = glGetError();
    if (e != GL_NO_ERROR) std::fprintf(stderr, "GL error %x at %s\n", e, what);
}

// --- Program ---

Program::~Program() {
    if (id_ && pfnDeleteProgram) pfnDeleteProgram(id_);
}

Program& Program::operator=(Program&& o) noexcept {
    if (this != &o) { if (id_ && pfnDeleteProgram) pfnDeleteProgram(id_); id_ = o.id_; o.id_ = 0; cache_ = std::move(o.cache_); }
    return *this;
}

namespace {

GLuint compileShader(GLenum type, const std::string& source, const std::string& name) {
    GLuint sh = pfnCreateShader(type);
    const char* src = source.c_str();
    GLint len = GLint(source.size());
    pfnShaderSource(sh, 1, &src, &len);
    pfnCompileShader(sh);
    GLint ok = GL_FALSE;
    pfnGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        std::string log = shaderLog(sh, false);
        std::fprintf(stderr, "shader compile failed (%s %s):\n%s\n", name.c_str(), type == GL_VERTEX_SHADER ? "vertex" : "fragment", log.c_str());
        pfnDeleteShader(sh);
        return 0;
    }
    return sh;
}

}  // namespace

bool Program::build(const std::string& vsSource, const std::string& fsSource, const std::string& name) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSource, name + ".vert");
    if (!vs) return false;
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSource, name + ".frag");
    if (!fs) { pfnDeleteShader(vs); return false; }
    GLuint prog = pfnCreateProgram();
    pfnAttachShader(prog, vs);
    pfnAttachShader(prog, fs);
    if (pfnBindAttribLocation) {
        // canonical scene attributes
        pfnBindAttribLocation(prog, kAttrPosition, "a_position");
        pfnBindAttribLocation(prog, kAttrNormal, "a_normal");
        pfnBindAttribLocation(prog, kAttrTexcoord, "a_texcoord");
        pfnBindAttribLocation(prog, kAttrBlendWeight, "a_blendweight");
        pfnBindAttribLocation(prog, kAttrBlendIndices, "a_blendindices");
        if (vsSource.find("a_position") != std::string::npos) pfnBindAttribLocation(prog, kAttrColor, "a_color");
        else if (vsSource.find("a_pos") != std::string::npos && vsSource.find("a_color") != std::string::npos)
            pfnBindAttribLocation(prog, 2, "a_color");   // fullscreen overlay
        pfnBindAttribLocation(prog, kAttrTangent, "a_tangent");
        pfnBindAttribLocation(prog, kAttrBinormal, "a_binormal");
        pfnBindAttribLocation(prog, kAttrTexcoord1, "a_texcoord1");
        pfnBindAttribLocation(prog, 8, "a_size");
        pfnBindAttribLocation(prog, 9, "a_texframe");
        pfnBindAttribLocation(prog, 6, "a_velocity");
        // fullscreen quad / overlay attributes (separate programs)
        if (vsSource.find("a_pos") != std::string::npos) pfnBindAttribLocation(prog, 0, "a_pos");
        if (vsSource.find("a_uv") != std::string::npos) pfnBindAttribLocation(prog, 1, "a_uv");
    }
    pfnLinkProgram(prog);
    pfnDeleteShader(vs);
    pfnDeleteShader(fs);
    GLint ok = GL_FALSE;
    pfnGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        std::string log = shaderLog(prog, true);
        std::fprintf(stderr, "program link failed (%s):\n%s\n", name.c_str(), log.c_str());
        pfnDeleteProgram(prog);
        return false;
    }
    if (id_) pfnDeleteProgram(id_);
    id_ = prog;
    cache_.clear();
    return true;
}

void Program::use() const { pfnUseProgram(id_); }

int Program::uniform(const std::string& name) {
    auto it = cache_.find(name);
    if (it != cache_.end()) return it->second;
    int loc = pfnGetUniformLocation(id_, name.c_str());
    cache_[name] = loc;
    return loc;
}

void Program::set1i(const std::string& n, int v) { int l = uniform(n); if (l >= 0) pfnUniform1i(l, v); }
void Program::set1f(const std::string& n, float v) { int l = uniform(n); if (l >= 0) pfnUniform1f(l, v); }
void Program::set2f(const std::string& n, float x, float y) {
    int l = uniform(n); if (l >= 0 && pfnUniform2f) pfnUniform2f(l, x, y);
}
void Program::set3f(const std::string& n, float x, float y, float z) { int l = uniform(n); if (l >= 0) pfnUniform3f(l, x, y, z); }
void Program::set3f(const std::string& n, const glm::vec3& v) { set3f(n, v.x, v.y, v.z); }
void Program::set4f(const std::string& n, float x, float y, float z, float w) { int l = uniform(n); if (l >= 0) pfnUniform4f(l, x, y, z, w); }
void Program::set4fv(const std::string& n, const float* v, int count) { int l = uniform(n); if (l >= 0) pfnUniform4fv(l, count, v); }
void Program::setMat4(const std::string& n, const glm::mat4& m) {
    int l = uniform(n);
    if (l >= 0) pfnUniformMatrix4fv(l, 1, GL_FALSE, &m[0][0]);
}
void Program::setMat4Array(const std::string& n, const float* m16, int count) {
    int l = uniform(n);
    if (l >= 0) pfnUniformMatrix4fv(l, count, GL_FALSE, m16);
}
void Program::setMat4Array(const std::string& n, const std::vector<glm::mat4>& ms) {
    int l = uniform(n);
    if (l < 0 || ms.empty()) return;
    std::vector<float> flat(ms.size() * 16);
    for (size_t i = 0; i < ms.size(); ++i) std::memcpy(flat.data() + i * 16, &ms[i][0][0], 16 * sizeof(float));
    pfnUniformMatrix4fv(l, GLint(ms.size()), GL_FALSE, flat.data());
}

// --- Mesh ---

Mesh::~Mesh() {
    if (vbo_ && pfnDeleteBuffers) pfnDeleteBuffers(1, &vbo_);
    if (ibo_ && pfnDeleteBuffers) pfnDeleteBuffers(1, &ibo_);
}

void Mesh::uploadRaw(const void* vertexData, size_t vertexBytes, const uint32_t* indices, size_t indexCount, int stride,
                     const std::vector<std::pair<int, int>>& attribs) {
    if (!pfnGenBuffers || indexCount == 0 || vertexBytes == 0) return;
    if (!vbo_) pfnGenBuffers(1, &vbo_);
    if (!ibo_) pfnGenBuffers(1, &ibo_);
    pfnBindBuffer(GL_ARRAY_BUFFER, vbo_);
    pfnBufferData(GL_ARRAY_BUFFER, GLsizeiptr(vertexBytes), vertexData, GL_STREAM_DRAW);
    pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_);
    pfnBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(indexCount * sizeof(uint32_t)), indices, GL_STREAM_DRAW);
    int offset = 0;
    for (const auto& [location, components] : attribs) {
        pfnVertexAttribPointer(location, components, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(intptr_t(offset)));
        pfnEnableVertexAttribArray(location);
        offset += components * int(sizeof(float));
    }
    indexCount_ = indexCount;
    rawAttribs_ = attribs;
    pfnBindBuffer(GL_ARRAY_BUFFER, 0);
    pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void Mesh::upload(const std::vector<CanonicalVertex>& verts, const std::vector<uint32_t>& indices) {
    if (!pfnGenBuffers) return;
    rawAttribs_.clear();
    if (!vbo_) pfnGenBuffers(1, &vbo_);
    if (!ibo_) pfnGenBuffers(1, &ibo_);
    pfnBindBuffer(GL_ARRAY_BUFFER, vbo_);
    pfnBufferData(GL_ARRAY_BUFFER, GLsizeiptr(verts.size() * sizeof(CanonicalVertex)), verts.data(), GL_STATIC_DRAW);
    pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_);
    pfnBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(indices.size() * sizeof(uint32_t)), indices.data(), GL_STATIC_DRAW);
    indexCount_ = indices.size();
    pfnBindBuffer(GL_ARRAY_BUFFER, 0);
    pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

namespace {

void bindCanonicalAttribs() {
    const GLsizei stride = kCanonicalStride;
    pfnVertexAttribPointer(kAttrPosition, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(0));
    pfnEnableVertexAttribArray(kAttrPosition);
    pfnVertexAttribPointer(kAttrNormal, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(12));
    pfnEnableVertexAttribArray(kAttrNormal);
    pfnVertexAttribPointer(kAttrTexcoord, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(24));
    pfnEnableVertexAttribArray(kAttrTexcoord);
    pfnVertexAttribPointer(kAttrBlendWeight, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(32));
    pfnEnableVertexAttribArray(kAttrBlendWeight);
    pfnVertexAttribPointer(kAttrBlendIndices, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(48));
    pfnEnableVertexAttribArray(kAttrBlendIndices);
    pfnVertexAttribPointer(kAttrColor, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(64));
    pfnEnableVertexAttribArray(kAttrColor);
    pfnVertexAttribPointer(kAttrTangent, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(80));
    pfnEnableVertexAttribArray(kAttrTangent);
    pfnVertexAttribPointer(kAttrBinormal, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(92));
    pfnEnableVertexAttribArray(kAttrBinormal);
    pfnVertexAttribPointer(kAttrTexcoord1, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(104));
    pfnEnableVertexAttribArray(kAttrTexcoord1);
}

void unbindCanonicalAttribs() {
    for (int i = 0; i < 8; ++i) pfnDisableVertexAttribArray(i);
    pfnDisableVertexAttribArray(kAttrTexcoord1);
}

}  // namespace

void Mesh::draw(uint32_t start, uint32_t count) const {
    if (!valid() || count == 0) return;
    if (start >= indexCount_) return;
    if (start + count > indexCount_) count = uint32_t(indexCount_ - start);
    pfnBindBuffer(GL_ARRAY_BUFFER, vbo_);
    pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_);
    if (!rawAttribs_.empty()) {
        int offset = 0;
        int stride = 0;
        for (const auto& a : rawAttribs_) stride += a.second * int(sizeof(float));
        for (const auto& [location, components] : rawAttribs_) {
            pfnVertexAttribPointer(location, components, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(intptr_t(offset)));
            pfnEnableVertexAttribArray(location);
            offset += components * int(sizeof(float));
        }
        glDrawElements(GL_TRIANGLES, GLsizei(count), GL_UNSIGNED_INT, reinterpret_cast<void*>(size_t(start) * 4));
        for (const auto& a : rawAttribs_) pfnDisableVertexAttribArray(a.first);
    } else {
        bindCanonicalAttribs();
        glDrawElements(GL_TRIANGLES, GLsizei(count), GL_UNSIGNED_INT, reinterpret_cast<void*>(size_t(start) * 4));
        unbindCanonicalAttribs();
    }
    pfnBindBuffer(GL_ARRAY_BUFFER, 0);
    pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void Mesh::drawAll() const { draw(0, uint32_t(indexCount_)); }

// --- Texture ---

Texture::~Texture() { if (id_) glDeleteTextures(1, &id_); }

void Texture::bind(GLenum unit) const {
    if (pfnActiveTexture) pfnActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(target_, id_);
}

void Texture::setWrap(bool clampU, bool clampV, bool mipmaps, bool nearest) {
    if (!id_) return;
    glBindTexture(target_, id_);
    GLint wrapU = clampU ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    GLint wrapV = clampV ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    glTexParameteri(target_, GL_TEXTURE_WRAP_S, wrapU);
    glTexParameteri(target_, GL_TEXTURE_WRAP_T, wrapV);
    if (target_ == GL_TEXTURE_CUBE_MAP) glTexParameteri(target_, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    GLint filter = nearest ? GL_NEAREST : GL_LINEAR;
    GLint minFilter = (mipmaps && mipmaps_) ? (nearest ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR) : filter;
    glTexParameteri(target_, GL_TEXTURE_MIN_FILTER, minFilter);
    glTexParameteri(target_, GL_TEXTURE_MAG_FILTER, filter);
}

void Texture::generateMipmaps() {
    if (!id_ || !pfnGenerateMipmap) return;
    glBindTexture(target_, id_);
    pfnGenerateMipmap(target_);
    mipmaps_ = true;
}

bool Texture::uploadRgba8(uint32_t w, uint32_t h, const uint8_t* rgba) {
    if (!id_) glGenTextures(1, &id_);
    target_ = GL_TEXTURE_2D;
    glBindTexture(GL_TEXTURE_2D, id_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(w), GLsizei(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    w_ = w; h_ = h; compressed_ = false; mipmaps_ = false;
    setWrap(false, false, false);
    return true;
}

bool Texture::uploadLevels(const std::vector<std::vector<uint8_t>>& rgbaLevels, uint32_t w, uint32_t h) {
    if (!id_) glGenTextures(1, &id_);
    target_ = GL_TEXTURE_2D;
    glBindTexture(GL_TEXTURE_2D, id_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    uint32_t lw = w, lh = h;
    size_t count = rgbaLevels.size();
    for (size_t i = 0; i < count; ++i) {
        glTexImage2D(GL_TEXTURE_2D, GLint(i), GL_RGBA8, GLsizei(lw), GLsizei(lh), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgbaLevels[i].data());
        lw = lw > 1 ? lw / 2 : 1; lh = lh > 1 ? lh / 2 : 1;
    }
    mipmaps_ = count > 1;
    w_ = w; h_ = h; compressed_ = false;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, GLint(count > 0 ? count - 1 : 0));
    setWrap(false, false, mipmaps_);
    return true;
}

bool Texture::uploadCompressed(const std::vector<std::vector<uint8_t>>& blocksLevels, uint32_t w, uint32_t h, GLenum internalFormat,
                               size_t bytesPerBlock, uint32_t blockW, uint32_t blockH) {
    if (!id_) glGenTextures(1, &id_);
    target_ = GL_TEXTURE_2D;
    glBindTexture(GL_TEXTURE_2D, id_);
    uint32_t lw = w, lh = h;
    size_t count = blocksLevels.size();
    for (size_t i = 0; i < count; ++i) {
        size_t bx = (lw + blockW - 1) / blockW;
        size_t by = (lh + blockH - 1) / blockH;
        GLsizei size = GLsizei(bx * by * bytesPerBlock);
        if (pfnCompressedTexImage2D)
            pfnCompressedTexImage2D(GL_TEXTURE_2D, GLint(i), internalFormat, GLsizei(lw), GLsizei(lh), 0, size, blocksLevels[i].data());
        lw = lw > 1 ? lw / 2 : 1; lh = lh > 1 ? lh / 2 : 1;
    }
    mipmaps_ = count > 1;
    w_ = w; h_ = h; compressed_ = true;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, GLint(count > 0 ? count - 1 : 0));
    setWrap(false, false, mipmaps_);
    return true;
}

bool Texture::uploadCubeRgba8(uint32_t w, uint32_t h, const uint8_t* const faces[6]) {
    if (!id_) glGenTextures(1, &id_);
    target_ = GL_TEXTURE_CUBE_MAP;
    glBindTexture(GL_TEXTURE_CUBE_MAP, id_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (int f = 0; f < 6; ++f)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, GL_RGBA8, GLsizei(w), GLsizei(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, faces[f]);
    w_ = w; h_ = h; mipmaps_ = false; compressed_ = false;
    setWrap(true, true, false);
    return true;
}

bool Texture::uploadCubeLevels(uint32_t w, uint32_t h, const std::vector<std::vector<uint8_t>>& faceRgba) {
    if (faceRgba.size() < 6) return false;
    const uint8_t* faces[6];
    for (int i = 0; i < 6; ++i) faces[i] = faceRgba[size_t(i)].data();
    return uploadCubeRgba8(w, h, faces);
}

bool Texture::uploadCubeCompressed(uint32_t w, uint32_t h, const std::vector<std::vector<uint8_t>>& faceBlocks, GLenum internalFormat,
                                   size_t bytesPerBlock) {
    if (faceBlocks.size() < 6 || !pfnCompressedTexImage2D) return false;
    if (!id_) glGenTextures(1, &id_);
    target_ = GL_TEXTURE_CUBE_MAP;
    glBindTexture(GL_TEXTURE_CUBE_MAP, id_);
    size_t bx = (w + 3) / 4, by = (h + 3) / 4;
    GLsizei size = GLsizei(bx * by * bytesPerBlock);
    for (int f = 0; f < 6; ++f)
        pfnCompressedTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, 0, internalFormat, GLsizei(w), GLsizei(h), 0, size,
                                faceBlocks[size_t(f)].data());
    w_ = w; h_ = h; mipmaps_ = false; compressed_ = true;
    setWrap(true, true, false);
    return true;
}

// --- FBO ---

Fbo::~Fbo() {
    if (fbo_ && pfnDeleteFramebuffers) pfnDeleteFramebuffers(1, &fbo_);
    if (colorTex_) glDeleteTextures(1, &colorTex_);
    if (depthRbo_ && pfnDeleteRenderbuffers) pfnDeleteRenderbuffers(1, &depthRbo_);
}

bool Fbo::create(uint32_t w, uint32_t h) {
    if (!pfnGenFramebuffers || !pfnRenderbufferStorage || !pfnFramebufferTexture2D) return false;
    w_ = w; h_ = h;
    if (!fbo_) pfnGenFramebuffers(1, &fbo_);
    if (!colorTex_) glGenTextures(1, &colorTex_);
    if (!depthRbo_) pfnGenRenderbuffers(1, &depthRbo_);

    glBindTexture(GL_TEXTURE_2D, colorTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(w), GLsizei(h), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    pfnBindRenderbuffer(GL_RENDERBUFFER, depthRbo_);
    pfnRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, GLsizei(w), GLsizei(h));

    pfnBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    pfnFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex_, 0);
    pfnFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRbo_);
    GLenum status = pfnCheckFramebufferStatus(GL_FRAMEBUFFER);
    pfnBindFramebuffer(GL_FRAMEBUFFER, 0);
    complete_ = status == GL_FRAMEBUFFER_COMPLETE;
    if (!complete_) {
        std::fprintf(stderr, "FBO incomplete: 0x%x\n", status);
        return false;
    }
    return true;
}

bool Fbo::createShadow(uint32_t w, uint32_t h) { return create(w, h); }

void Fbo::bind() const { if (pfnBindFramebuffer) pfnBindFramebuffer(GL_FRAMEBUFFER, fbo_); }
void Fbo::unbind() const { if (pfnBindFramebuffer) pfnBindFramebuffer(GL_FRAMEBUFFER, 0); }

void Fbo::bindColor(GLenum unit, const char*) const {
    if (pfnActiveTexture) pfnActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, colorTex_);
}

}  // namespace sushi::gl
