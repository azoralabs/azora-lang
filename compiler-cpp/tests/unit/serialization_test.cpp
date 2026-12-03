// The serializer methods a pack's decorators ask for, derived from the roles
// the decorators carry rather than from their names.
#include "unit.h"

#include "base/arena.h"
#include "frontend/lexer.h"
#include "frontend/parser.h"
#include "semantic/serialization_deriver.h"

#include <set>

using namespace azora;

namespace {

const char* const DERIVE = R"(annot @Derive for .Annot {
    fin generator: String
    fin role: String
    fin provider: String = ""
    fin conversionProvider: String = ""
    fin providerModule: String = ""
    fin conversionModule: String = ""
}
)";

const char* const DECORATORS = R"(@Derive(generator: "serializer", role: "all", provider: "std", conversionProvider: "convert")
annot @Serializable for .Pack {
    fin ignoreUnknownFields: Bool = false
    fin encodeDefaults: Bool = true
}
@Derive(generator: "serializer", role: "azon", provider: "std", conversionProvider: "convert")
annot @AzonSerializable for .Pack {
    fin ignoreUnknownFields: Bool = false
    fin encodeDefaults: Bool = true
}
@Derive(generator: "serializer", role: "name")
annot @SerialName for .Field { fin value: String = "" }
@Derive(generator: "serializer", role: "ignore")
annot @SerialIgnore for .Field
@Derive(generator: "serializer", role: "required")
annot @SerialRequired for .Field
)";

/** What deriving for [body], with [decorators] declared, made. */
struct Derived {
    explicit Derived(const std::string& body, const std::string& decorators = DECORATORS)
        : result(SerializationDeriver::derive(arena, Parser(arena, Lexer(DERIVE + decorators + body).tokenize()).parse())) {
        for (const std::string& error : result.errors) errors += error + "\n";
    }

    /** The methods `impl`s give [type]. */
    std::set<std::string> methodsOf(const std::string& type) const {
        std::set<std::string> methods;
        for (const TopLevel& item : result.program.items) {
            const TopLevelImpl* impl = as<TopLevelImpl>(item);
            if (impl == nullptr || impl->typeName != type) continue;
            for (const FuncDecl& method : impl->methods) methods.insert(method.name);
        }
        return methods;
    }

    Arena arena;
    SerializationDeriver::Result result;
    std::string errors;
};

const std::set<std::string> EVERY_METHOD = {"toSerialValue", "fromSerialValue", "toAzon", "fromAzon"};

}  // namespace

TEST(aSerializablePackGetsEverySerializerMethod) {
    Derived user("@Serializable(ignoreUnknownFields: true, encodeDefaults: false)\n"
                 "pack User {\n    fin name: String = \"\"\n    fin age: Int = 0\n    fin enabled: Bool = true\n}");
    EXPECT_EQ("", user.errors);
    EXPECT(user.methodsOf("User") == EVERY_METHOD);
}

TEST(theTextOnlyDecoratorGivesTheSameMethods) {
    Derived user("@AzonSerializable pack AzonUser { fin name: String = \"\" }");
    EXPECT_EQ("", user.errors);
    EXPECT(user.methodsOf("AzonUser") == EVERY_METHOD);
}

TEST(aFieldsImplMetadataTakesPart) {
    Derived user("@Serializable pack User {\n    fin name: String = \"\"\n    fin password: String = \"\"\n}\n"
                 "impl SerialName(value: \"display_name\") for User::name {}\nimpl SerialIgnore for User::password {}");
    EXPECT_EQ("", user.errors);
    EXPECT(user.methodsOf("User").count("toSerialValue") == 1);
}

TEST(whatASerializablePackMayNotHold) {
    EXPECT_IN("both SerialIgnore and SerialRequired",
              Derived("@Serializable pack User { fin password: String = \"\" }\n"
                      "impl SerialIgnore for User::password {}\nimpl SerialRequired for User::password {}")
                  .errors);
    EXPECT_IN("ignored field 'User::password' requires a default", Derived("@Serializable pack User { @SerialIgnore fin password: String }").errors);
    EXPECT_IN("share wire name 'value'",
              Derived("@Serializable pack User {\n    @SerialName(\"value\") fin first: String = \"\"\n"
                      "    @SerialName(\"value\") fin second: String = \"\"\n}")
                  .errors);
    EXPECT_IN("non-serializable type 'Address'",
              Derived("pack Address { fin city: String = \"\" }\n@Serializable pack User { fin address: Address = Address() }").errors);
}

TEST(aNestedSerializablePackIsAccepted) {
    Derived user("@Serializable pack Address { fin city: String = \"\" }\n@Serializable pack User { fin address: Address = Address() }");
    EXPECT_EQ("", user.errors);
    EXPECT(user.methodsOf("Address") == EVERY_METHOD);
    EXPECT(user.methodsOf("User") == EVERY_METHOD);
}

TEST(theRolesDoNotDependOnTheDecoratorsNames) {
    Derived user("@WireModel pack User {\n    @WireKey(\"display_name\") fin name: String = \"\"\n    @SkipWire fin password: String = \"\"\n}",
                 R"(@Derive(generator: "serializer", role: "all", provider: "std", conversionProvider: "convert")
annot @WireModel for .Pack {
    fin ignoreUnknownFields: Bool = false
    fin encodeDefaults: Bool = true
}
@Derive(generator: "serializer", role: "name")
annot @WireKey for .Field { fin value: String = "" }
@Derive(generator: "serializer", role: "ignore")
annot @SkipWire for .Field
@Derive(generator: "serializer", role: "required")
annot @NeedWire for .Field
)");
    EXPECT_EQ("", user.errors);
    EXPECT(user.methodsOf("User").count("toSerialValue") == 1);
}
