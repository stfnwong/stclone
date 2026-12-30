/*
 * SHADER
 * A shader object
 *
 */


#include <iostream>
#include <fstream>
#include <SDL2/SDL.h>
#include "Shader.hpp"
#include "Shadertoy.hpp"
#include "StockShaders.hpp"
#include "VertexArt.hpp"

// ======== SHADER ======== //

void check_shader_error(GLuint shader, GLuint flag, bool is_program, const std::string& err_msg)
{
    GLint success = 0;
    GLchar error[1024];

    if(is_program)
        glGetProgramiv(shader, flag, &success);
    else
        glGetShaderiv(shader, flag, &success);

    if(success == GL_FALSE)
    {
        if(is_program)
            glGetProgramInfoLog(shader, sizeof(error), NULL, error);
        else
            glGetShaderInfoLog(shader, sizeof(error), NULL, error);

        std::cout << "[" << __func__ << "] " << err_msg << " '"
            << error << "'" << std::endl;
    }
}


/*
 * load_shader()
 */
std::string load_shader(const std::string& filename)
{
    std::ifstream file;

    file.open(filename.c_str());

    std::string output;
    std::string line;

    if(file.is_open())
    {
        while(file.good())
        {
            getline(file, line);
            output.append(line + "\n");
        }
    }
    else
    {
        std::cout << "[" << __func__ << "] failed to loader shader from file " << filename << std::endl;
        return std::string("");
    }

    return output;
}

/*
 * Shader
 * We actually expect all the checking to be done by the caller rather than here.
 */
Shader::Shader() 
{
    this->program = 0;
    this->shader[0] = 0;
    this->shader[1] = 0;
}

Shader::Shader(const std::string& vert_fname, const std::string& frag_fname) : Shader()
{
    this->init(vert_fname, frag_fname);
}

/*
 * compile_shader()
 * Returns the shader handle or 0 on failure.
 */
static GLuint compile_shader(GLenum type, const std::string& source, const std::string& fname)
{
    GLint success;
    GLchar info_log[512];
    const GLchar* code = source.c_str();

    std::cout << "[" << __func__ << "] compiling shader [" << fname << "].... ";

    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &code, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &success);

    if(!success)
    {
        std::cout << " FAILED" << std::endl;
        glGetShaderInfoLog(s, 512, NULL, info_log);
        std::cout << "[" << __func__ << "] shader compilation log '" 
            << info_log << "' " << std::endl;
        glDeleteShader(s);
        return 0;
    }

    std::cout << " SUCCESS" << std::endl;

    return s;
}

/*
 * Shader::init()
 * Construct a new program locally. If the program builds correctly then the newly 
 * built program replaces the previous program. On build failure the previous program
 * is left in place. If `vert_fname` is empty we use the stock full screen triangle 
 * shader as the vertex shader.
 *
 * A vertex shader with no #version is wrapped as a vertexshaderart.com style shader.
 * If `frag_fname` is empty we use the stock fragment shader which outputs v_color
 * (for vertex passes). A fragment shader with no #version is wrapped as a Shadertoy
 * shader if it has mainImage(), or in a vertex pass as a WebGL style one using
 * gl_FragColor. Common code goes into every wrapped shader.
 */
int Shader::init(const std::string& vert_fname, const std::string& frag_fname, const std::string& common_fname)
{
    GLint success;

    const bool vertex_pass = !vert_fname.empty();
    const std::string vert_name = vertex_pass ? vert_fname : STOCK_VERTEX_NAME;
    const std::string frag_name = frag_fname.empty() ? STOCK_FRAGMENT_NAME : frag_fname;
    std::string vshader_source = vertex_pass ? load_shader(vert_fname) : stock_vertex_source();
    std::string fshader_source = frag_fname.empty() ? stock_fragment_source() : load_shader(frag_fname);

    if(vshader_source == "" || fshader_source == "")
        return -1;

    std::string common_source;
    if(common_fname != "")
    {
        common_source = load_shader(common_fname);
        if(common_source == "")
            return -1;
    }
    bool common_used = false;

    if(vertex_pass && !has_version_directive(vshader_source))
    {
        std::cout << "[" << __func__ << "] [" << vert_name << "] has no #version, wrapping as a vertexshaderart style shader" << std::endl;
        vshader_source = wrap_vertex_art_source(vshader_source, common_source);
        common_used = true;
    }

    if(!frag_fname.empty() && is_shadertoy_source(fshader_source))
    {
        std::cout << "[" << __func__ << "] [" << frag_name << "] has no #version, wrapping as a Shadertoy shader" << std::endl;
        fshader_source = wrap_shadertoy_source(fshader_source, common_source);
        common_used = true;
    }
    else if(!frag_fname.empty() && vertex_pass && !has_version_directive(fshader_source))
    {
        std::cout << "[" << __func__ << "] [" << frag_name << "] has no #version, wrapping as a WebGL style fragment shader" << std::endl;
        fshader_source = wrap_vertex_art_fragment(fshader_source, common_source);
        common_used = true;
    }

    if(!common_source.empty() && !common_used)
    {
        std::cout << "[" << __func__ << "] [" << vert_name << "] and [" << frag_name << "] both have a #version, not adding common code from ["
            << common_fname << "]" << std::endl;
    }

    GLuint vs = compile_shader(GL_VERTEX_SHADER, vshader_source, vert_name);
    if(!vs)
        return -1;

    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fshader_source, frag_name);
    if(!fs)
    {
        glDeleteShader(vs);
        return -1;
    }

    // Create the program
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);

    // For now we just fix the attributes here. Not sure it its worth trying to make this more dynamic?
    glBindAttribLocation(prog, 0, "position");
    glBindAttribLocation(prog, 1, "tex_coord");

    glLinkProgram(prog);
    check_shader_error(prog, GL_LINK_STATUS, true, "ERROR: Failed to link program");
    glGetProgramiv(prog, GL_LINK_STATUS, &success);
    if(!success)
    {
        glDeleteProgram(prog);
        glDeleteShader(vs);
        glDeleteShader(fs);
        return -1;
    }

    glValidateProgram(prog);
    check_shader_error(prog, GL_VALIDATE_STATUS, true, "ERROR: Failed to validate program");

    // swap in the new program
    this->release();
    this->program = prog;
    this->shader[0] = vs;
    this->shader[1] = fs;

    return 0;
}

/*
 * Shader::release()
 */
void Shader::release(void)
{
    if(this->program > 0)
    {
        for(int i = 0; i < 2; ++i)
        {
            glDetachShader(this->program, this->shader[i]);
            glDeleteShader(this->shader[i]);
        }
        glDeleteProgram(this->program);
    }

    this->program = 0;
    this->shader[0] = 0;
    this->shader[1] = 0;
}

Shader::~Shader() 
{
    this->release();
}

// operators 
Shader& Shader::operator=(const Shader& that)
{
    this->program = that.program;
    this->shader[0] = that.shader[0];
    this->shader[1] = that.shader[1];

    return *this;
}

/*
 * Shader::ok()
 */
bool Shader::ok(void) const
{
    return (this->program > 0) ? true : false;
}

void Shader::use(void)
{
    if(this->program > 0)
        glUseProgram(this->program);
}


/*
 * Shader::load()
 */
int Shader::load(const std::string& vert_fname, const std::string& frag_fname, const std::string& common_fname)
{
    return this->init(vert_fname, frag_fname, common_fname);
}

/*
 * Shader::getAttrib()
 */
int Shader::getAttrib(const std::string& a) const
{
    return glGetAttribLocation(this->program, a.c_str());
}

/*
 * Shader::getUniform()
 */
int Shader::getUniform(const std::string& u) const
{
    return glGetUniformLocation(this->program, u.c_str());
}

void Shader::setUniform2f(const std::string& uname, float x, float y)
{
    int u =  this->getUniform(uname);
    if(u != -1)
        glUniform2f(u, x, y);
}

void Shader::setUniform3f(const std::string& uname, float x, float y, float z)
{
    int u =  this->getUniform(uname);
    if(u != -1)
        glUniform3f(u, x, y, z);
}

void Shader::setUniform4f(const std::string& uname, float x, float y, float z, float w)
{
    int u =  this->getUniform(uname);
    if(u != -1)
        glUniform4f(u, x, y, z, w);
}
