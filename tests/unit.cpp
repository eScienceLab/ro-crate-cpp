#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_vector.hpp>

#include <ro-crate.hpp>

#include <stdexcept>

#include "test_helpers.hpp"

using rocrate::Entity;
using rocrate::ROCrate;

// ------------------------------------------------------------------------------
// Unit tests for Entity class
// ------------------------------------------------------------------------------

TEST_CASE("Ensure entity creation occurs without throwing", "[unit]") {
    ROCrate crate;
    crate.createEntity("#alice", {"Person"});
}

TEST_CASE("Ensure entity creation throws if no types are provided", "[unit]") {
  // Adding an entity with an empty types vector should throw an invalid_argument exception
  ROCrate crate;
  REQUIRE_THROWS_AS(crate.createEntity("#thing", std::vector<std::string>{}), std::invalid_argument);
}

TEST_CASE("Ensure set by map succeeds with valid input", "[unit]") {
    ROCrate crate;
    Entity& alice = crate.createEntity("#alice", {"Person"});
    std::map<std::string, std::string> properties = {
        {"name", "Alice"},
        {"description", "One of hopefully many Contextual Entities"}
    };
    REQUIRE_NOTHROW(alice.set(properties));
}

TEST_CASE("Rejects empty property names in map", "[unit]") {
    ROCrate crate;
    Entity& entity = crate.createEntity("#thing", {"Thing"});
    std::map<std::string, std::string> properties = {
        {"name", "value"},
        {"", "value"} // Invalid property name
    };

    REQUIRE_THROWS_AS(entity.set(properties), std::invalid_argument);    
}

TEST_CASE("Ensure atomic set by map fails if any property is invalid", "[unit]") {
    ROCrate crate;
    Entity& entity = crate.createEntity("#thing", {"Thing"});
    std::map<std::string, std::string> properties = {
      {"name", "value"},
      {"", "value"} // Invalid — should abort the whole call
    };

    REQUIRE_THROWS_AS(entity.set(properties), std::invalid_argument);
    REQUIRE_FALSE(entity.getProperties().contains("name"));
}   

TEST_CASE("Ensure set by value succeeds with valid input", "[unit]") {
    ROCrate crate;
    Entity& alice = crate.createEntity("#alice", {"Person"});
    REQUIRE_NOTHROW(alice.set("name", "Alice"));
    REQUIRE_NOTHROW(alice.set("description", "One of hopefully many Contextual Entities"));
}

TEST_CASE("Rejects empty property names", "[unit]") {
    ROCrate crate;
    Entity& entity = crate.createEntity("#thing", {"Thing"});

    REQUIRE_THROWS_AS(entity.set("", "value"), std::invalid_argument);
}

TEST_CASE("Rejects empty property values", "[unit]") {
    ROCrate crate;
    Entity& entity = crate.createEntity("#thing", {"Thing"});

    REQUIRE_THROWS_AS(entity.set("name", ""), std::invalid_argument);
}

TEST_CASE("Rejects direct ID assignment", "[unit]") {
    ROCrate crate;
    Entity& entity = crate.createEntity("#thing", {"Thing"});

    REQUIRE_THROWS_AS(entity.set("@id", "#thing"), std::invalid_argument);
}

TEST_CASE("Rejects empty entity IDs", "[unit]") {
    ROCrate crate;

    REQUIRE_THROWS_AS(
        crate.createEntity("", {"Thing"}),
        std::invalid_argument
    );
}

TEST_CASE("Rejects empty link property names", "[unit]") {
    ROCrate crate;
    Entity& source = crate.createEntity("#source", {"Thing"});
    Entity& target = crate.createEntity("#target", {"Thing"});

    REQUIRE_THROWS_AS(
        target.set("", source),
        std::invalid_argument
    );
}

TEST_CASE("Ignore duplicate key-value pairs", "[unit]") {
    ROCrate crate;
    Entity& entity = crate.createEntity("#thing", {"Thing"});

    REQUIRE_NOTHROW(entity.set("name", "value"));
    REQUIRE_NOTHROW(entity.set("name", "value")); // Should not throw, but also not add a duplicate

    REQUIRE(entity.getProperties().at("name").size() == 1); // Should only have one "name" property
}

// -------------------------------------------------------------------------------
// Unit tests for RO-Crate class
// -------------------------------------------------------------------------------

TEST_CASE("ROCrate with a custom root data entity id produces a detached crate", "[unit]") {
  rocrate::ROCrate crate("https://example.org/datasets/123");

  REQUIRE(crate.hasEntity("https://example.org/datasets/123"));
  REQUIRE_FALSE(crate.hasEntity("./"));
  REQUIRE(crate.hasEntity("ro-crate-metadata.json"));
}

TEST_CASE("Detached RO-Crate's metadata descriptor links to the custom root data entity", "[unit]") {
  rocrate::ROCrate crate("https://example.org/datasets/123");

  const auto properties = crate.getEntity("ro-crate-metadata.json").getProperties();
  REQUIRE(properties.at("about").front().value == "https://example.org/datasets/123");
}

TEST_CASE("Standard RO-Crate produced if no rood data entity id provided", "[unit]") {
  rocrate::ROCrate crate;

  REQUIRE(crate.hasEntity("./"));  
}
          
TEST_CASE("hasEntity returns true/false correctly", "[unit]") {
  rocrate::ROCrate crate;
  REQUIRE(crate.hasEntity("./"));
  REQUIRE_FALSE(crate.hasEntity("#nonexistent"));
}

TEST_CASE("Get entity throws if entity not found", "[unit]") {
  // Create a crate 
  rocrate::ROCrate crate;

  // Attempt to get an entity that does not exist
  REQUIRE_THROWS_AS(crate.getEntity("#bob"), std::runtime_error);
}

TEST_CASE("getEntities get a valid list of entities", "[unit]") {
  rocrate::ROCrate crate;
  crate.createEntity("#alice", {"Person"});
  crate.createEntity("#bob", {"Person"});

  rocrate::EntityRegister entities = crate.getEntities();
  REQUIRE(entities.size() == 4); // 2 added + 2 default (root metadata and dataset)
}

TEST_CASE("RO-Crate initilises with valid root metadata and dataset entities", "[unit]") {
  // Create a crate
  rocrate::ROCrate crate;
  
  // Check that the root metadata entity exists
  REQUIRE_NOTHROW(crate.getEntity("ro-crate-metadata.json"));
  
  // Check that the root dataset entity exists
  REQUIRE_NOTHROW(crate.getEntity("./"));
}

TEST_CASE("createEntity returns a mutable reference into the crate", "[unit]") {
  rocrate::ROCrate crate;
  Entity& alice = crate.createEntity("#alice", {"Person"});

  alice.set("name", "Alice");
  crate.getEntity("#alice").set("description", "Updated");

  SUCCEED("No exceptions thrown, can't currently assert on entity values as they are not exposed in the API");
}

TEST_CASE("Context can be added without error", "[unit]") {
  rocrate::ROCrate crate;

  REQUIRE_NOTHROW(crate.addContext("example", "https://example.com/context.jsonld"));
}

TEST_CASE("Duplicate context doesn't throw", "[unit]") {
  rocrate::ROCrate crate;

  REQUIRE_NOTHROW(crate.addContext("example", "https://example.com/context.jsonld"));
  REQUIRE_NOTHROW(crate.addContext("example", "https://example.com/context.jsonld"));
  
}

TEST_CASE("Add context throws if context value is empty", "[unit]") {
  rocrate::ROCrate crate;
  REQUIRE_THROWS_AS(crate.addContext("example", ""), std::invalid_argument);
}

TEST_CASE("Add context throws if context key is empty", "[unit]") {
  rocrate::ROCrate crate;
  REQUIRE_THROWS_AS(crate.addContext("", "https://example.com/context.jsonld"), std::invalid_argument);
}

TEST_CASE("Add context with and without prefix (key) yields correct JSON-LD output", "[unit]") {
  rocrate::ROCrate crate;

  // Add context with prefix
  crate.addContext("example", "https://example.com/context.jsonld");

  // Add context without prefix
  crate.addContext("https://example.com/context2.jsonld");

  // Check that the context has been added correctly
  const auto& context = crate.getContext();
  REQUIRE(context.size() == 1);
  REQUIRE(context.contains("example"));

  // Check that remote (without prefix) context is present
  const auto& remoteContext = crate.getRemoteContext();
  REQUIRE_THAT(
    crate.getRemoteContext(),
    Catch::Matchers::UnorderedEquals(std::vector<std::string>{
      "https://w3id.org/ro/crate/1.3/context",
      "https://example.com/context2.jsonld"
    })
  );

  // Roundtrip the crate to JSON-LD and back to ensure the contexts are preserved
  const std::string outputPath =
    std::string(TEST_SOURCE_DIR) + "/add-context.out.json";
  crate.writeOut(outputPath);

  REQUIRE_RO_CRATE_FILE_EQUAL_BY_ID(
    std::string(TEST_SOURCE_DIR) + "/tests/fixtures/add-context.json",
    outputPath
  );

  // Read the crate back in and check that the contexts are still present
  rocrate::ROCrate crate2;
  REQUIRE_NOTHROW(crate2.readIn(outputPath));
  crate2.writeOut(outputPath + ".roundtrip.json");

  REQUIRE_RO_CRATE_FILE_EQUAL_BY_ID(
    std::string(TEST_SOURCE_DIR) + "/tests/fixtures/add-context.json",
    outputPath + ".roundtrip.json"
  );
}

TEST_CASE("getContext returns the correct combined context", "[unit]") {
  rocrate::ROCrate crate;

  // Add context with prefix
  crate.addContext("example", "https://example.com/context.jsonld");

  // Add context without prefix
  crate.addContext("https://example.com/context2.jsonld");

  // Get the combined context and check that it contains both entries
  const auto& context = crate.getContext();
  REQUIRE(context.size() == 1);
  REQUIRE(context.contains("example"));

  // Check that remote (without prefix) context is present
  const auto& remoteContext = crate.getRemoteContext();
  REQUIRE_THAT(
    crate.getRemoteContext(),
    Catch::Matchers::UnorderedEquals(std::vector<std::string>{
      "https://w3id.org/ro/crate/1.3/context",
      "https://example.com/context2.jsonld"
    })
  );
}

TEST_CASE("Add entity throws if ID is empty", "[unit]") {
  rocrate::ROCrate crate;

  REQUIRE_THROWS_AS(crate.createEntity("", {"Person"}), std::invalid_argument);
}

TEST_CASE("Add entity rejects entities with duplicate IDs", "[unit]") {
  // Create a crate and add an entity
  rocrate::ROCrate crate;

  Entity& alice = crate.createEntity("#alice", {"Person"});
  alice.set("name", "Alice");

  // Attempt to add another entity with the same ID
  REQUIRE_THROWS_AS(crate.createEntity("#alice", {"Person"}), std::runtime_error);
}

TEST_CASE("Write out RO-Crate to JSON-LD without throwing", "[unit]") {
  rocrate::ROCrate crate;

  Entity& alice = crate.createEntity("#alice", {"Person"});
  alice.set("name", "Alice");

  REQUIRE_NOTHROW(crate.writeOut("ro-crate-metadata.json"));
}

TEST_CASE("Read in RO-Crate from JSON-LD without throwing", "[unit]") {
  rocrate::ROCrate crate;

  REQUIRE_NOTHROW(
    crate.readIn(
      std::string(TEST_SOURCE_DIR) + "/tests/fixtures/minimal-example-of-ro-crate.json"
    )
  );
}

TEST_CASE("Read in RO-Crate with an entity typed with an array of types", "[unit]") {
  rocrate::ROCrate crate;

  REQUIRE_NOTHROW(
    crate.readIn(
      std::string(TEST_SOURCE_DIR) + "/tests/fixtures/entity-with-multiple-types.json"
    )
  );

  const std::string outputPath =
    std::string(TEST_SOURCE_DIR) + "/entity-with-multiple-types.out.json";
  crate.writeOut(outputPath);

  REQUIRE_RO_CRATE_FILE_EQUAL_BY_ID(
    std::string(TEST_SOURCE_DIR) + "/tests/fixtures/entity-with-multiple-types.json",
    outputPath
  );
}
