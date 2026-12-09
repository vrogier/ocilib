#include "ocilib.h"

/* JSON DOM demo : requires Oracle client library 21c or higher */

void err_handler(void *ctx, OCI_Error *err)
{
    (void)ctx;

    printf("%s\n", OCI_ErrorGetString(err));
}

/* recursively dump a JSON DOM tree */

void print_node(OCI_JsonNode *node, OCI_Int32 depth)
{
    OCI_UInt32 i, n;

    switch (OCI_JsonNodeGetType(node))
    {
        case OCI_JNT_OBJECT:
        {
            printf("{\n");
            n = OCI_JsonNodeGetFieldCount(node);
            for (i = 0; i < n; i++)
            {
                OCI_JsonNode *field = OCI_JsonNodeGetFieldByIndex(node, i + 0);

                printf("%*s\"%s\": ", depth + 2, "", OCI_JsonNodeGetFieldName(node, i));
                print_node(field, depth + 2);
                OCI_JsonNodeFree(field);
            }
            printf("%*s}\n", depth, "");
            break;
        }
        case OCI_JNT_ARRAY:
        {
            printf("[\n");
            n = OCI_JsonNodeGetItemCount(node);
            for (i = 0; i < n; i++)
            {
                OCI_JsonNode *item = OCI_JsonNodeGetItem(node, i + 0);

                printf("%*s", depth + 2, "");
                print_node(item, depth + 2);
                OCI_JsonNodeFree(item);
            }
            printf("%*s]\n", depth, "");
            break;
        }
        case OCI_JNT_STRING:
        {
            printf("\"%s\"\n", OCI_JsonNodeGetString(node, NULL));
            break;
        }
        case OCI_JNT_NULL:
        {
            printf("null\n");
            break;
        }
        default:
        {
            printf("<type %u>\n", OCI_JsonNodeGetType(node));
            break;
        }
    }
}

int main(void)
{
    OCI_JsonNode *root, *emp, *skills, *item;
    OCI_Char     *text;
    OCI_Size      len;

    OCI_Environment *env = OCI_EnvironmentCreate(err_handler, NULL, NULL, OCI_ENV_DEFAULT);

    if (!env)
    {
        return EXIT_FAILURE;
    }

    const char *db  = getenv("OCILIB_DEMO_DB");
    const char *usr = getenv("OCILIB_DEMO_USR");
    const char *pwd = getenv("OCILIB_DEMO_PWD");

    OCI_AuthInfo *auth = OCI_AuthInfoCreate(env);
    OCI_AuthInfoSetCredentials(auth, usr, pwd);

    OCI_Connection * cn = OCI_ConnectionCreate(auth, db);

    /* parse a JSON text into a descriptor */

    OCI_Json * json = OCI_JsonCreate(cn);

    OCI_JsonLoadText(json,
                     "{\"employee\":{\"name\":\"Fred\",\"skills\":[\"sql\",\"c\"]}}",
                     0, OCI_JTV_ALLOW_NONE, OCI_JTE_UTF8);

    OCI_JsonSetMutable(json, TRUE);

    /* navigate the DOM tree */

    root   = OCI_JsonGetRoot(json);
    emp    = OCI_JsonNodeGetFieldByName(root, "employee");
    skills = OCI_JsonNodeGetFieldByName(emp, "skills");

    item = OCI_JsonNodeGetFieldByName(emp, "name");
    printf("employee.name = %s\n", OCI_JsonNodeGetString(item, NULL));
    OCI_JsonNodeFree(item);

    /* mutate the DOM : append an item to the skills array */

    item = OCI_JsonNodeCreateString(json, "plsql", 0);
    OCI_JsonNodeAppendItem(skills, item);
    OCI_JsonNodeFree(item);

    OCI_JsonNodeFree(skills);
    OCI_JsonNodeFree(emp);
    OCI_JsonNodeFree(root);

    /* dump the resulting DOM */

    root = OCI_JsonGetRoot(json);
    print_node(root, 0);
    OCI_JsonNodeFree(root);

    /* serialize the document back to text */

    OCI_JsonToText(json, 0, NULL, &len);
    text = (OCI_Char *) malloc((len + 1) * sizeof(OCI_Char));

    len++;
    OCI_JsonToText(json, 0, text, &len);

    printf("serialized: %s\n", text);
    free(text);

    OCI_JsonFree(json);
    OCI_ConnectionFree(cn);
    OCI_AuthInfoFree(auth);
    OCI_EnvironmentFree(env);

    return EXIT_SUCCESS;
}
