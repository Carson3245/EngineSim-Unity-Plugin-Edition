#include "../include/compiler.h"

#include <cstdlib>
#include <string>
#include <filesystem>
#include <vector>

namespace {
    void AddSearchPath(piranha::Compiler *compiler, const std::filesystem::path &path) {
        if (!std::filesystem::exists(path)) return;
        std::string s = path.string();
        for (char &c : s) {
            if (c == '\\') c = '/';
        }
        if (!s.empty() && s.back() != '/') s.push_back('/');
        compiler->addSearchPath(s.c_str());
    }
}

es_script::Compiler::Output *es_script::Compiler::s_output = nullptr;

es_script::Compiler::Compiler() {
    m_compiler = nullptr;
}

es_script::Compiler::~Compiler() {
    assert(m_compiler == nullptr);
}

es_script::Compiler::Output *es_script::Compiler::output() {
    if (s_output == nullptr) {
        s_output = new Output;
    }

    return s_output;
}

void es_script::Compiler::initialize() {
    m_compiler = new piranha::Compiler(&m_rules);
    m_compiler->setFileExtension(".mr");

    m_compiler->addSearchPath("../../es/");
    m_compiler->addSearchPath("../es/");
    m_compiler->addSearchPath("es/");

    const char *root = std::getenv("ENGINE_SIM_ROOT");
    if (root != nullptr && root[0] != '\0') {
        std::string base(root);
        for (char &c : base) {
            if (c == '\\') c = '/';
        }
        if (!base.empty() && base.back() == '/') base.pop_back();
        std::string esPath = base + "/es/";
        std::string assetsPath = base + "/assets/";
        m_compiler->addSearchPath(esPath.c_str());
        m_compiler->addSearchPath(assetsPath.c_str());
    }

    const std::filesystem::path cwd = std::filesystem::current_path();
    AddSearchPath(m_compiler, cwd / "Assets" / "Plugins" / "EngineSim" / "es");
    AddSearchPath(m_compiler, cwd / "Assets" / "Plugins" / "EngineSim" / "assets");
    AddSearchPath(m_compiler, cwd / "external" / "engine-sim" / "es");
    AddSearchPath(m_compiler, cwd / "external" / "engine-sim" / "assets");
    AddSearchPath(m_compiler, cwd / "EngineSim" / "es");
    AddSearchPath(m_compiler, cwd / "EngineSim" / "assets");

    m_rules.initialize();
}

bool es_script::Compiler::compile(const piranha::IrPath &path) {
    bool successful = false;

    std::ofstream file("error_log.log", std::ios::out);
    piranha::IrCompilationUnit *unit = m_compiler->compile(path);
    if (unit == nullptr) {
        file << "Can't find file: " << path.toString() << "\n";
    }
    else {
        const piranha::ErrorList *errors = m_compiler->getErrorList();
        if (errors->getErrorCount() == 0) {
            unit->build(&m_program);

            m_program.initialize();

            successful = true;
        }
        else {
            for (int i = 0; i < errors->getErrorCount(); ++i) {
                printError(errors->getCompilationError(i), file);
            }
        }
    }

    file.close();

    return successful;
}

es_script::Compiler::Output es_script::Compiler::execute() {
    const bool result = m_program.execute();

    if (!result) {
        // Todo: Runtime error
    }

    return *output();
}

void es_script::Compiler::destroy() {
    m_program.free();
    m_compiler->free();

    delete m_compiler;
    m_compiler = nullptr;
}

void es_script::Compiler::printError(
    const piranha::CompilationError *err,
    std::ofstream &file) const
{
    const piranha::ErrorCode_struct &errorCode = err->getErrorCode();
    file << err->getCompilationUnit()->getPath().getStem()
        << "(" << err->getErrorLocation()->lineStart << "): error "
        << errorCode.stage << errorCode.code << ": " << errorCode.info << std::endl;

    piranha::IrContextTree *context = err->getInstantiation();
    while (context != nullptr) {
        piranha::IrNode *instance = context->getContext();
        if (instance != nullptr) {
            const std::string instanceName = instance->getName();
            const std::string definitionName = (instance->getDefinition() != nullptr)
                ? instance->getDefinition()->getName()
                : "<Type Error>";
            const std::string formattedName = (instanceName.empty())
                ? "<unnamed> " + definitionName
                : instanceName + " " + definitionName;

            file
                << "       While instantiating: "
                << instance->getParentUnit()->getPath().getStem()
                << "(" << instance->getSummaryToken()->lineStart << "): "
                << formattedName << std::endl;
        }

        context = context->getParent();
    }
}
