# Each subdirectory is one library. Dependencies only point one way:
#
#   basic  <-  lex  <-  parse  <-  driver
#          <-  ast  <-  parse
#                   <-  sema     <-  driver
#                   <-  codegen  <-  driver
add_subdirectory(basic)
add_subdirectory(lex)
add_subdirectory(ast)
add_subdirectory(parse)
add_subdirectory(sema)
add_subdirectory(codegen)
add_subdirectory(driver)
