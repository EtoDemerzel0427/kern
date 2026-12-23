# Each subdirectory is one library. Dependencies only point one way:
#
#   basic  <-  lex  <-  parse  <-  driver
#          <-  ast  <-  parse
#                   <-  sema                       <-  driver
#                   <-  kir  <-  lower    <-  driver
#                            <-  codegen  <-  driver
add_subdirectory(basic)
add_subdirectory(lex)
add_subdirectory(ast)
add_subdirectory(parse)
add_subdirectory(hir)
add_subdirectory(sema)
add_subdirectory(kir)
add_subdirectory(lower)
add_subdirectory(codegen)
add_subdirectory(driver)
